# Native catalog census with checked index closure

- Status **[I]** for the measured exact native owner and inline BIGINT profile.
- Requirements `GFS-TX-001`, `GFS-STORAGE-001`, `GFS-FINAL-PAGED-HTAP-001`.
- Decision [ADR 0090](../../adr/0090-v3-checked-catalog-census.md).
- Composition [logical catalog accounting](v3-paged-catalog-accounting.md),
  [private checkpoint reuse](v3-private-paged-sql.md),
  [private preparation](v3-concurrent-private-preparation.md) and
  [immutable durable transport](v3-durable-read-overlap.md).

An exact file-backed census still validates the complete reached catalog and
row contents before a new transaction can reuse its logical extent. A
persisted count or an external page checksum by itself cannot establish
membership, schema validity, canonical byte charges or index closure for
untrusted file bytes. The measured native admission path can share completed
page-open work while retaining the existing row/index verification contract.
There is no persistent format, publication, snapshot or recovery change.

## Full consolidation visitor [I]

The private [consolidation stage](v3-paged-consolidation.md) can borrow
the same checked inline path under a stable native owner. Its full row
callback still consumes each decoded cell. Only a fixed-width measurement
callback can request the reduced projection. Ordinary arbitrary visitors,
callback page readers and recovery keep the separate validation routes.

## Exact owner and guarded state

The caller holds the existing serialized file authority throughout a
current-root scan, or retains the exact registered epoch under shared file
access. During a reader-overlap window the immutable-root nonintersection
proof protects the reached bytes and stable file health. Callback readers,
recovering memory catalogs, and external-key indexes use ordinary validation.
No cached page crosses a table, file owner, generation or measurement.

For an inline unary or pair BIGINT index, retain at most one checked frame per
active lookup depth. Its immutable image, `PageRef`, file identity and
schema/index binding own the borrowed node view together. Every row still
uses the ordinary checked lookup with the same typed comparator, routed
slot, expected height, inherited lower and upper fences and exact RowId
comparison, or the exact successor refinement below. A frame hit charges
the ordinary logical page-read admission
without repeating its immutable body decode or physical transfer. An absent
or mismatched frame reopens the requested page with the existing checked
reader. A failed optional allocation selects the ordinary scratch frame.
A failed page open retains no view. The complete census and its physical
error outcome remain private until the encompassing measurement succeeds.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Ready, exact native owner | Begin the ordinary metadata and row-directory census. For an admitted unary BIGINT key, initialize an empty checked path and empty coverage observation. | A private measurement. |
| Visit a live row | Check locator, record owner, schema payload and exact primary-key lookup in the existing order. Recognize fully admitted nonnullable BIGINT record carriers through the checked projection decoder. For those without a compound constraint, only the key coordinate, when present, is needed after validating every tag or compact carrier. For an admitted dense BIGINT segment, copy through the existing checked dense cursor. | Exact row charge; any unsupported record carrier takes the ordinary decoder. |
| Checked path observation, first row | Require every selected slot on the path from root to leaf to be the first slot. Retain the checked page, selected ordinal and node size at each visited depth. | Beginning of a complete ordered coverage witness, or permanently decline this optional proof. |
| Checked path observation, next row | Find the first differing slot of the old and new paths. All preceding page/slot coordinates must be identical. At divergence the same checked node advances exactly one slot. Every departing descendant must have reached its last slot and every newly entered descendant must start at its first slot. The depth and immutable node geometry must agree. | An exactly consecutive traversal. Equal, reversed, skipped or unprovable paths permanently decline closure. |
| Finish rows, all ordinary presence and segment checks passed | Require a nonempty coverage witness and the last slot at every depth. Its node openings and inherited fences cover the entire reachable tree. The first path adds its length to the distinct index-node count; each divergence adds precisely the newly entered descendant count. | Complete one-to-one index closure, or ordinary full index walk. |
| Complete coverage | Debit the omitted full walk's exact logical index-node read count before returning its key cardinality. All its checked inline nodes, fences and leaf positions were visited in the row lookups, with identical RowIds. | The ordinary checked key count without a second physical index scan. A read-budget failure uses the existing first diagnostic. |
| Declined coverage | Run the ordinary full index walk after the row census. | The original count, extra-key, fence, reachability or I/O error. Prior observations never authorize omitted checks. |
| Finish or reject | Destroy every private frame and observation. On success retain only the complete logical extent under its existing epoch/cache authority. | Existing success or first reached failure; no new publication or persistent state. |

A successful path observation is recorded only after the ordinary lookup
returns an exact live RowId. A missing key, malformed page or a row-budget
failure still rejects before any extent or coverage can escape. On a valid
first-to-last consecutive path the checked branch order enumerates each
reachable child once. Each visited leaf slot corresponds to one live row
and each live row has an exact checked key/RowId. Strict node ordering and
inherited child fences imply no additional leaf slot can exist without
breaking consecutive coverage. Thus the original final leaf-cardinality
check follows, including height-zero roots and a singleton. An adversarial
extra entry, gap, duplicate or omitted child declines coverage, leaves
row lookup errors authoritative and reaches the ordinary index walk.

A fixed logical BIGINT row charge is exactly `9 * C` canonical bytes and
`C` cells for `C` checked nonnullable BIGINT columns. The admitted width
fits the inline row decoder and logical limits; the schema has no compound
key. A successful projection validates the complete carrier and all tags,
including ordinary tagged, compact signed and narrow signed layouts. Row
or overflow carriers that cannot establish this proof run the complete
decoder in its original encounter order. The segment schema and reached
tile validation remain ordinary checked owners. The canonical charge is
settled after the exact unary index lookup, preserving row/cell limits,
byte-limit order and the full comparison for every actual row. Nullable and
variable-width schemas and compound-key observations keep their original
row callback and deferred constraints.

## Exact same-leaf successor and typed pair census

The immutable inline index interpretation also covers lexicographically
ordered signed BIGINT pairs. A complete preceding exact row hit with retained
frames at every lookup depth enables an adjacent same-leaf lookup under the
same measurement owner. Both keys use the index's declared coordinate order.
The branch fences and leaf order previously checked on the actual path imply
that a key exactly equal to the next slot in that leaf has the same branch
route and height. The cached leaf yields that slot's checked RowId.

| State and guard | Action | Result |
| --- | --- | --- |
| Completed consecutive exact lookup, every frame retained and bound, next leaf slot present | Compare the next slot's complete key with the row's actual key. | If equal, debit all pages of that exact path in one logical read-budget operation. The row still verifies the returned RowId and its canonical byte/cell/row budget before any measurement can succeed. |
| Successful adjacent exact hit | Advance the last path's leaf ordinal by one. All other coordinates and the distinct node count remain unchanged. | The ordinary consecutive coverage witness advances with no additional comparison over ancestor fences. |
| A slot boundary, inversion, skipped slot, different key or unretained frame | Select the ordinary checked lookup with its previous page admission, edge and exact-key checks. | Re-establish the retained-frame witness only after an exact hit. If coverage is declined, keep the ordinary final traversal. |
| Insufficient path allowance | Reject with the same page-read budget diagnostic as the ordinary cached traversal. | All frames on this previously checked immutable path would require only logical debit; there is no intervening page-open or external-key failure to hide. |
| Nonnullable fixed-width row-backed indexed pair table during native measurement | Validate every reached row locator and entire inline carrier, obtain both declared key coordinates through the existing checked projection, and run exact index verification. | Charge the same canonical row bytes and cells through the fixed-width visitor, retaining the strict encounter-order fact as two typed coordinates. A malformed or unsupported carrier runs the ordinary row decoder in encounter order and uses the same typed pair observation. |
| Native file measurement or recovery under its exact current or retained root | Read each reached row page into its private record scratch through the existing typed File reader. | Preserve envelope, expected table and schema, slot geometry, locator and record checks and read debit; bypass the duplicate envelope decode/copy of the ordinary generic reader. Callback readers retain their original route. |

The same-leaf shortcut is private to the verified native census. No
construction, index, directory, row payload or extent trust is inferred on
reopen from persisted counts or checksums. Every reached row is still
validated. The first unproved negative point lookup still needs its complete
independent directory confirmation because an untrusted index may omit a
matching live row. Exact pair ordering needs only two retained coordinates,
and a non-monotone observation permanently declines its strict-order fact.
An index key mismatch still precedes the row-footprint debit and a later
malformed record. Any rejection destroys the private scan, so no advanced
slot, extent or partial page-read count escapes.

For `L` reached leaves, `I` reachable index nodes, `H` maximum lookup
depth, `F` maximum checked node occupancy, and `R` consecutive matching rows with all private frames
available, every leaf performs at most one ordinary lookup at entry.
Within its leaf, each row compares one typed key, charges constant
integer work and advances exactly one ordinal. Comparison work is
`O(R + L H log(F) + I F)` including the checked node openings and
closure observation. Native index I/O remains `O(I)`; retained memory is
the existing bounded frame array and constant extra typed state. A
declined successor costs one bounded key comparison, with the original
worst-case per-row lookup and optional final traversal thereafter. These
bounds include the necessary full row-byte validation and directory page
I/O as separately described below.

The native fixtures must compare canonical extent, order facts, read-budget
boundaries and first failures with the ordinary scanner on multiple leaves
and branch levels. Include both fixed key domains, reversed encounter
order, missing or extra entries between same-leaf hits, wrong mapped RowId
before a later malformed row, all three inline carriers, and exact retained
owner/recovery checks. Native measurements must separate the complete cold
checkpoint from later bounded pair mutation preparation and the first
unproved SELECT miss.

## Bounds and refinement obligations

For `R` reached live rows, `B` payload bytes, maximum branch depth `H`,
maximum `F` checked slots per index node, and `I` reachable index nodes,
ordinary lookup comparison and page-validation work is at most
`O(R H (F + log(F)))` plus row bytes and the final `O(I F)` verification.
Bounded checked path reuse removes repeated node validation and transfer;
worst-case key order can still miss a frame at every depth. Checked
monotone coverage opens each node once, so its native index I/O is `O(I)`
and comparison/closure work is `O(I F + R H log(F))`. An unsupported or
nonmonotone path adds at most the ordinary final traversal and bounded
coverage comparisons; once declined, no further closure tracking is
necessary. Retained memory is at most `H + 1 <= 33` private page images and
fixed path coordinates, plus existing tree scratch; no allocation depends
on the table cardinality. Fixed-width admission reads `O(B)` source bytes
for required storage checks and assembles no owning `Row` per admitted
inline record. The enclosing scan preserves the existing logical read,
cell, row and byte ceilings independently of physical read reduction.

Verify exact byte, cell and row totals for empty, singleton, sorted and
unsorted BIGINT tables, compact/narrow/ordinary carriers, mixed and
consolidated layouts, current and retained roots, and through the public
first-write path. Cover keys crossing leaf and branch boundaries, reversed
encounter order, skipped/extra entries, wrong RowId, malformed carrier,
actual reached read failure and the original read-budget outcome. Compare
first errors to the ordinary scanner, including a bad row after an earlier
key mismatch. Retain native paired preparation, throughput and RSS
observations. General persisted extent authentication and skipping reached
row payload validation on cold untrusted files remain open.

The implementation reuses the ordinary lookup in `src/storage/paged/primary_index.cpp`
and the native census in `src/catalog/paged_catalog_reader.cpp`. The Release
reader fixtures exercise a two-level index, all three fixed row carriers,
extra first, intervening and last leaf entries, and a competing malformed
row after the first key error. The fault-engine cold writer fixture observes
2,048 rows and four index nodes. The ordinary census requests 4,100 physical
index page reads. The sorted census requests four, and the reverse census
requests eight through the retained ordinary final walk. The corresponding
first SQL statement requests six and ten. Exact lower read-budget rejection,
a newly reached leaf I/O failure and every committed cell are independently
checked. See the [native read witness](../../../engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/cold-census-read-witness.log).

The paired cold writer campaign compares identical ordinary and group/COW
settings at 10,000 and 100,000 rows, one and eight writers, with 64 disjoint
updates and five matched repetitions. Its 100 accepted observations record
all cells after publication and reopen, timing and process metrics. At
100,000 rows and eight grouped writers, the median first-round maximum
preparation falls from 818.365 to 20.378 ms. Complete throughput rises from
69.91 to 544.31 operations/s, against 249.77 for the external reference,
with eight acknowledged generations in both V3 arms. Peak RSS changes from
14.688 to 14.781 MiB. At 10,000 rows and eight writers, first-round
preparation falls from 81.181 to 2.462 ms. The warm singleton preparation
at 100,000 rows rises from 108.250 to 178.750 µs in the group/COW profile;
its complete throughput remains below the reference. The source identity,
independent replay and matched ratios are retained in the
[cold writer report](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/cold-writer-results.md).

## Same-leaf and typed pair qualification

The [native reader fixture](../../../tests/paged_catalog_reader_tests.cpp)
compares both unary and pair domains over two branch levels with multiple
entries in each leaf, signed tuple coordinates, repeated leading keys,
ordinary, compact and exceptional narrow carriers, complete and inverted
encounter order, extra and missing same-leaf slots, and a wrongly mapped
adjacent RowId preceding a malformed later record. A separate malformed
selected carrier exercises the ordinary fallback. The fixture compares the
first reached error at every logical page allowance through the ordinary
traversal's end and verifies canonical extent, strict pair order, pinned
predecessor reads, independently reopened successor and full recovery.

The [reopened](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-results.md)
and [retained-checkpoint](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-results.md)
campaigns retain 36 matched observations each, with exact prior and
candidate native archives and the same three-BIGINT pair fixture, query
inputs, controls and full value oracle through one million rows. The
reopened profile completes its original point probes before the first
mutation. Its first UPDATE includes full checkpoint admission. The
retained-checkpoint profile independently times an exact missing-pair
DELETE and rollback before measuring the successful mutations.

| Rows | Prior first UPDATE (ms) | Candidate first UPDATE (ms) | Paired candidate/prior | Prior checkpoint warmup (ms) | Candidate checkpoint warmup (ms) | Paired candidate/prior |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 0.495 | 0.209 | 0.427 | 0.464 | 0.170 | 0.367 |
| 10,000 | 3.939 | 0.821 | 0.208 | 3.838 | 0.786 | 0.205 |
| 100,000 | 40.956 | 7.179 | 0.174 | 41.275 | 7.355 | 0.183 |
| 1,000,000 | 475.179 | 72.782 | 0.153 | 474.389 | 70.922 | 0.150 |

The million-row separate checkpoint establishment has paired ratio
0.14950 and the first prepared UPDATE has ratio 0.15317. The bounded
preparation after that checkpoint measures 97.125 µs for UPDATE and
108.875 µs for DELETE, versus previous medians of 105.041 and 103.375 µs.
The external reference medians are 18.333 and 23.708 µs. Durable UPDATE
plus checkpoint is 15.739 ms and DELETE plus checkpoint is 12.857 ms;
their paired ratios are 0.947 and 1.153. The isolated 1k reopened load
has paired ratio 1.069, while the subsequent DELETE prepare controls at
10k and 100k increase by 12.3% and 16.2%, with absolute median increases
of approximately 3 and 11 µs. The retained million-row process peak RSS
changes from 14.344 to 14.375 MiB against 9.531 MiB reference; final
main extent 84.063 MiB and attributed writes 219.711 MiB are unchanged.
Complete cold pair verification remains linear. The first unproved
reopened miss is 57.496 ms in the million-row reopened profile versus
60.299 ms previously and 5.667 µs reference. Repeated absence on the
checked retained interval takes 1.833 µs versus 5.000 µs reference.
These measured boundaries qualify the admitted exact successor and
fixed row visitor refinements while retaining the cost of independently
verifying untrusted cold rows.

## One-step physical maintenance [I]

### Optional promotion of independent accounting [I]

When the current extent is absent or belongs to an older anchor, apply
the current writer's admission to the single private checkpoint under both
gates. See `current_measured_extent` in `src/core/paged_transaction.cpp`
and `Database::reclaim_pages` in `src/core/database.cpp`.
Require the exact registered predecessor owner, its
entire anchor, an independent completed measurement within the current
logical page allowance and an ordered witness for every unindexed compound
key. A spool-only uniqueness check is insufficient. Copy only its numeric
accounting and qualified directory references into a private candidate
before the storage call. End the borrow before the reachability walk.

An ineligible proof or allocation failure discards this optimization and
continues ordinary reclamation. A storage error, blocked snapshot or zero
result discards the candidate. Only a nonzero acknowledged transition
installs the candidate by nonthrowing move and advances its anchor in the
same critical section as SQL publication. The existing exact owned extent
takes precedence. No SQL checkpoint, snapshot pin or query authority
crosses this boundary.

For T cached tables, checking and copying costs O(T) time and O(T) temporary
and successor space with no additional file reads. The existing exact
extent route takes O(1) additional work. A declined attempt adds at most
the bounded check and copy to ordinary reclamation and leaves the next
writer's ordinary measurement and first failure authoritative. Verify a
rolled-back cold writer followed by reclamation and an unrelated append,
an incompatible compound proof, stale and absent measurements, allocation
failure, no-op, blocked reader and indeterminate publication. Native
qualification of this extension is pending.

### Existing owned accounting

Hold the single writer and exclusive read gate. Before reclaim, admit the
optional owned extent only when its entire anchor equals the registered
current predecessor. Copy no epoch handle that could itself prevent reuse.
A nonzero successful reclamation is the storage proof of a checked physical
successor preserving the qualified catalog reference. It publishes only
Reserve images and the RootSet. Transfer the admitted byte, row, cell, table
and key-order accounting by replacing the bounded anchor before releasing
the gate. This is constant additional time, retained and temporary space,
with zero extra reads and no allocations after acknowledgement. All work of
the original reachability walk and redo remains charged to reclamation.

A missing or stale proof, no-op, blocked snapshot, declined transport or
unknown outcome cannot upgrade the evidence. Never rebind retained SQL
checkpoints, secondary lane witnesses, borrowed locators or construction
authority to the successor. Reopening retains ordinary validation. A fault
on an untouched primary leaf during the next unrelated append must stay
unreached when the exact predecessor accounting was already established.

## Accounting after a checked direct rewrite [I]

Refines GFS-STORAGE-001 and GFS-TX-001. Under exclusive writer and file
authority, an accepted direct UPDATE retains the exact row count, schema and
required BIGINT width and changes no key. A direct DELETE visits all live
rows before planning and leaves a stable encounter subsequence. If each
column has a fixed required BIGINT cell charge, removing R rows of width C
removes R*C cells and exactly R*C*9 logical bytes. Empty deletions preserve
the payload extent for any schema. For other shapes, charge only selected
rows in the existing predicate traversal. Use the private SQL row codec's
canonical extent including every NULL tag, BOOLEAN byte, DATE, DECIMAL
scale and exact TEXT length, including embedded zeroes and overflow values.
Saturate an inadmissible debit above the catalog limit and continue the
ordinary predicate walk. The optional charge owns no row, allocates nothing
and introduces no read, SQL work debit or diagnostic. An earlier error or
final parameter mismatch discards the complete candidate. The fixed-width
case retains its constant-time count after the scan. Mixed layouts add
O(R*C) cell visits, constant scratch and zero payload copies. A successful direct mutation must
clear the affected directory rank witness. Preserve compound encounter
order only as a previously proved subsequence. Unrelated qualified directories
and schema facts keep their exact previous references.

The private one-table plan supplies the TableId, admitted live counts
and exact removed byte count under its actual base. Before publication borrow
only the exact owned extent or independently measured current extent under
the ordinary checkpoint guard. The optional borrowed vector must become
an independent copy before any durability boundary. A failed allocation,
absent proof, differing count, arithmetic failure or unsupported shape
declines reuse without changing statement admission. Do not start a census
to fill missing evidence. Validate suffix debits before changing the first
entry. On success install only acknowledged accounting for the actual
successor. On no plan, rollback, failure or poison retain the old binding.
Do not promote a supplied accounting vector into a construction or full audit.

Copying and suffix accounting cost O(T) time and at most one optional
O(T) allocation with T <= 128. Owned fixed-size replacement can reuse the
existing vector. No new file reads, scan, wire fields or snapshot pin.
A decline adds this bounded effort before the next independently charged
catalog verification. Exercise first and last relation, holes, no match,
mixed schema, partial deletion, retained private checkpoint, old snapshot,
fallback and the first reached failure before installation. Native checks
against full catalog measurement remain open.
