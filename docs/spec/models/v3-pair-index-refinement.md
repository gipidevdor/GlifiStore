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
| Index miss with a matching admitted proof | Settle the prior directory read count when it fits the current remaining allowance. Require the exact row, byte and visit admission and either strict interval containment or exclusion by the coordinate bounds below. Finish the terminal cursor with no further row traversal. |
| Failed guard, callback cursor, invalid epoch, tighter allowance, prior failed scan | Preserve the ordinary checked walk. Never reuse an earlier failed or incomplete traversal. No reused proof can suppress a reached index/row corruption; every hit still validates the current typed record or a complete exact hit witness of that owner. |

### Component bounds of a retained census [I]

Before reaching the first live tuple, initialize eight empty boxes with
signed minima at the greatest representable value and maxima at the least.
Map the leading coordinate to its unsigned residue modulo eight. Within each
box combine the two signed component minima by minimum and maxima by maximum.
Concatenation of checked prefixes combines corresponding boxes independently.
Every admitted live tuple contributes to its own box, including the last one
and any tuple omitted from the index. Neither coordinate permits NULL.
The [ordered fold](#ordered-reduction-of-projected-pair-runs-i) may contribute
one leading key with both extrema of its fully admitted trailing group.

After a checked end, every occurrence of a probe must be in the box selected
by its leading coordinate. An empty box or either coordinate strictly outside
that box excludes the queried tuple. Each box lies inside the complete
component bounds, preserving every prior global exclusion. For example, when
the only groups are (1,1), (2,2), (3,3) and (4,4), learning absence of (2,1)
also excludes (4,2) inside both global ranges and outside the learned tuple gap.
Signed extremes need no key subtraction. First coordinates differing by eight
may collide, widening the box. A collision, endpoint equality or membership
inside both bounds requires the original open tuple gap or the ordinary walk.
A matching index hit keeps its ordinary validation. Any failed prefix, including
a malformed final record, discards all observations. Publication and reuse
share the same owner, profile, logical page debit and allowance guards.

For G admitted groups, the component fold uses four signed comparisons and
one direct box selection per group. It stores 32 signed words per proof.
The four private intervals of each of four retained bindings use at most
4096 bytes of coordinate bounds per lane. The four shared intervals use at
most another 1024 bytes per owner. A stack candidate costs 256 bytes of bounds
on the cold path. No new page transfer, allocation per observation, retries
or collision chains are needed. All-colliding input retains the prior global
component exclusions and strict gap. Check both signed extremes, empty and
colliding boxes, an unindexed live tuple, altered budgets and a replacement
epoch before relying on an exclusion across lanes.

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

## Sharing completed pair censuses between native lanes [I]

Before admitting readers, a durable owner with multiple lanes may lend
one four-slot ring to its binding caches. Allocation decline leaves local
proofs usable. Each slot contains a value copy of the complete pair witness,
weak epoch identity, generation, exact table descriptor and schema allowance.
An immutable descriptor in that epoch fixes the schema and key order.
The ring owns no pages, schema strings, lane bindings or snapshot pins.

| State and guard | Transition and outcome |
| --- | --- |
| Fresh admitted native owner and physical tuple miss | Try local proofs first. On a local decline, try the ring under its own mutex. Require identical live epoch pointer and ownership, generation, descriptor and schema allowance, then the same visit, row and remaining page checks. Charge the original directory debit once and stop on a proved absence. |
| Full successful independent directory traversal | Install the local proof. Optionally publish a copy at the ring head and advance modulo four. An incomplete traversal, index hit, callback or reused proof never publishes a shared witness. |
| Contention, expired or changed owner, inadmissible limits or no matching proof | Perform the ordinary authoritative walk from the original position. The ring cannot suppress an index error or independently authorize an index hit. |

Each caller retains the file gate and its private binding through the operation.
The ring only tries its mutex, never waits for a scan or takes the gate, and
performs no I/O or callbacks inside the critical section. It exchanges O(1)
fixed data per miss. Simultaneous cold misses may independently scan the same
rows. A stalled lane never forces another lane to share its mutable state.
Check handoff with the original lane blocked, tighter allowances, changed
generations, in-domain gaps, exact live endpoints and omitted entries.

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

## Cold authoritative directory runs [I]

The native unary and pair BIGINT negative scan can accept a
[checked record run](v3-row-cursor.md) on a complete row-backed table.
Borrow the ordinary reader's checked record page once for the exact physical
incarnation. In directory order require every slot, its own expected RowId
and version, payload shape, row admission and negative match before touching
the next record. Keep the existing owning decode for any declined projection
at that same position. An omitted matching key still rejects immediately.
Malformed payloads, wrong identities, allocation failures and tight logical
allowances retain the scalar diagnostic. Only complete traversal may publish
the bounded absence interval. There is no new persisted authority. A first
negative remains linear in the live rows plus reached pages and payloads.
Check a late omitted key, a mismatched slot, reordered and updated records
and admission on both sides of a run boundary against ordinary visitation.

## Bounded checked projection of a directory run [I]

Before an absence scan evaluates a row-only BIGINT run, bind one or two
key ordinals and require that its full logical row, cell and resident charge
fits. For relative-birth pages the ordinary page opener already proved
strictly increasing nonwrapping RowIds and one common version. If the
one-based slot interval is contained and its endpoints match consecutive
directory identities, every enclosed identity matches by monotonicity.
The directory has already admitted the exact page incarnation. This
argument supplies no evidence about the values or the integrity of the index.

Read each admitted payload in order, enforcing the existing canonical
carrier checks, including a non-key exception, into private fixed scratch.
Decline on any unsupported record, endpoint, packing, shape or allowance.
Decline has no logical debit, page fetch, published observation or diagnostic.
Replay that run on the already borrowed page with the original per-slot
checks. Thus a prior omitted key still wins over a later malformed cell.
On success compare projected keys in directory order, charging the exact
prefix through the first contradiction or the entire run. No partial
absence witness survives an error. Empty and single-slot fragments keep
the ordinary route.

For R visited records, B bytes checked, P reached pages, and K in {1,2},
the complete path takes O(R + B + P) time and the same page transfers.
At most one extra private pass over each declined run is possible. Scratch
is bounded by K times the leaf capacity in signed coordinates, reused across
pages, with no retained payload or new persistent state. An untrusted
omission still requires inspecting every live key in the worst case.
Exercise a noninitial slot, a gap in physical identities, a changed birth,
out-of-bounds slots, exceptional coordinates, malformed payloads, and an
earlier omitted key under both exact and insufficient budgets.

## Checked constant record widths inside the cold scan [I]

Given a checked relative-birth page, restrict the requested one-based interval
to the admitted slot count before offset arithmetic. A common positive extent
requires every individual length to agree. Endpoint offsets or a total byte
count alone cannot prove this because interior lengths may compensate.
The page opener already proved strict contiguous offsets and exact last-byte
closure. Borrow exactly the resulting byte range until the cursor leaves
that page. This range proves only geometry. The ordinary dense identity and
birth witness remains mandatory before evaluating the keys.

For an admitted unary or pair projection, charge the full original logical
row allowance independently of physical width. Use a constant stride only
for exact compact BIGINT images under that schema. Verify every magic,
carrier and reserved byte before using the validated ordinals, decoding
signed little-endian lanes in key order. Mixed carriers retain the ordinary
checked projection. A declined private projection publishes no values or
absence, and replays at the original slot, preserving earlier omissions,
corruption, scratch charge, and first reached budget failure. No unchecked
page, unchecked index count, generation number alone or previous process
may establish absence. The proof does not change the wire format or WAL.

Per run of R slots with K admitted coordinates, width admission is O(R)
and projection O(RK), including one scalar retry after decline. The largest
run stays bounded by one directory leaf. Extra retained bytes and page reads
are zero. Compare every coordinate against independent record projection for
noninitial runs, compensating lengths, reversed ordinal order, negative
signed limits, wrong budgets and damaged later headers. Measure the first
miss after reopen and retained queries separately against the prior build.

## Borrowed checked coordinates of a cold run [I]

Both owned projection and synchronous comparison require the same checked
slot interval, identities, admitted ordinals, widths and logical byte budget.
For a uniformly compact carrier inspect every complete record prefix before
returning a read-only strided view. Its coordinate k at row i is the signed
little-endian word at the checked cell offset plus i times the admitted
stride. The record length and validated ordinal confine that word to the
same image as ordinary decoding. Keep the existing private scratch projection
for heterogeneous records. A malformed record declines the entire attempt
before comparison and replays the original typed traversal in encounter
order. The owning consumer still receives all keys in declared order.

Borrow only until the cursor chooses another page or scratch is reused.
This synchronous loan performs O(R) identity and prefix validation and O(RK)
coordinate reads for R records of K selected keys. It removes R times K
scratch writes and corresponding reads on uniform compact records. Bounded
scratch still accommodates the heterogeneous fallback. No page, publication,
read budget, first contradiction or directory authority changes. Exercise
the same projection and malformed-header oracles under both consumers.

## Ordered reduction of projected pair runs [I]

After successful private projection and complete logical allowance admission,
partition the checked consecutive key sequence into maximal adjacent groups
with the same leading coordinate. A group whose leading coordinate equals
the probe still tests each complete tuple in encounter order and stops at
the first omitted key. The same applies to a scalar callback with one row.
If the leading coordinate differs, all members belong strictly to one side
of the query. Fold the signed extrema of the second coordinate without
assuming monotone insertion. The maximum supplies the only candidate for
the lower neighbor on the lesser side, and the minimum supplies the only
candidate for the upper neighbor on the greater side. Both extrema always
contribute to the global component bounds. Signed comparisons avoid all
arithmetic on key values. No unchecked tuple, inferred run or index count
can establish absence.

The fold is associative under concatenation of same-side groups by signed
minimum and maximum, with the original empty proof as identity. Replay a
declined projection unchanged. Preserve complete prefix charge through the
first contradiction and publish only after complete traversal. For R typed
rows and G such groups, including groups at matching leading keys,
tuple-neighbor work is O(G) and carrier validation and coordinate reduction
remain O(R) for fixed width. Worst-case G = R on alternating keys. No extra
page reads, allocation, retained data or unbounded state are introduced.
Exercise unordered second coordinates, repeated leading keys on either side,
omitted keys in the middle of a run, signed extremes and exact budgets.

### Fixed groups within the ordered reduction [I]

For a checked, uniformly compact run, import each eight-byte prefix using the
ordinary little-endian decoder. Bitwise OR of each prefix XOR the exact expected
constant is zero precisely when every row is canonical. Empty or unsupported
runs cannot reach this reduction. An aggregate mismatch discards the private
view, even if an earlier key might match. The existing scalar replay then
selects the first reached outcome. No header value controls an address.

On the strict leading-key side only, inspect four remaining projected first
coordinates at a time. Equality to the current leading value is the conjunction
of four exact signed comparisons. Consume a complete equal group using the
signed extrema of its four trailing coordinates. A group that differs advances
only by the ordinary checked prefix, with no bound contribution from the
speculative suffix. The matching leading domain still visits every coordinate
in order. Retention decline performs ordered equality only. Incomplete groups
keep scalar reduction. Key arithmetic never forms a signed difference.

For R admitted rows this needs one prefix reduction and at most a constant
number of coordinate loads per row, including a failed four-lane attempt,
with O(1) private storage. A constant leading run reduces continuation branches
to one per four admitted rows plus at most three scalar tail checks. Alternating
keys stay O(R). Preserve the previous prefix debit, encounter order, key
extrema and page transfers independently. Check lengths around four, groups
with changed interior leading values and late invalid headers against the
authoritative row decoder. Only measured native results can qualify the route.

### One leading load at a group boundary [I]

After private admission of the complete projection, the tuple walk keeps
one current leading coordinate for the next unconsumed row. On leaving a
strict-side group, transfer the first unequal leading coordinate directly
to the next group without fetching it again. The first unexamined trailing
coordinate remains due at this position. A token is local to this immutable
projection and expires at its end. On a matching leading coordinate the next
row is a singleton again. At each transition all earlier live tuples have
been admitted and folded, a matching tuple stops in encounter order, and
the number of remaining rows strictly decreases.

When retention is unavailable, the only observable is exact tuple equality.
Inspect the leading coordinate before touching the trailing coordinate,
which is needed for equality only on a matching lead. All ordinary slot,
version, carrier, cell and allowance guards precede this step, including
validation of non-key cells. A malformed projection still follows scalar
replay. A private retained witness never crosses a contradiction or error.

On R fully admitted, nonretained records with S matching leading coordinates,
the equality consumer needs R leading loads and S trailing loads. Retained
folding removes one repeated leading access for every strict group boundary
inside a projection. The existing bounded speculative three-lane checks
may still touch a future suffix on mixed groups. Work remains O(R), page
reads and logical charges stay identical, and the extra state is O(1).
Check an unindexed live key immediately after an unequal group, alternating
leading values, extreme signed words and the no-retention route.

### Fixed-width prefix admission across checked runs [I]

In the private native directory-only BIGINT walk, W is the checked nonzero
column count and B the checked complete logical cell charge times W.
From counters (r,c,b) take A = min(row remainder, cell remainder divided by W,
resident remainder divided by B), rounding down. Width zero declines. A private
counter P starts at zero. Its logical cursor is (r+P,c+PW,b+PB). No index,
row-page, owner, callback or directory count participates in deriving A.

An admitted checked run may consume exactly its empty prefix plus the first
contradictory row, if present, only when its entire count fits A−P. Increase
P by that exact consumption. The invariant P ≤ A bounds all three settlements
and their products. Reads, directory visits, slot validation, carrier checking
and key comparisons still take place in the same encounter order and settle
their own separate allowances. Their native page gates never inspect the
deferred shape counters.

Before entering any scalar row or replay, settle the pending charge, even
when the run declined on extent, shape, contents or budget. A successful
ordinary prefix restarts admission from its actual counters. Settle again
at visitor completion before checking the complete relation or returning
its first error. No private projection or incomplete witness may escape.

For G admitted runs and S scalar stretches, compute constant-width shape
capacity O(S+1) times and compare count once per run. Settlement of the
catalog extent now requires O(S+1) updates for the admitted portions.
All scalar work, worst-case O(R) validation of R live rows, logical I/O,
bounded scratch and limit diagnostics remain unchanged. Check a full run
followed by a malformed or over-budget record, an omitted key exactly at
the residual boundary, and a final relation with a bad consolidated count.

### Matching leading peer groups [I]

When the current leading coordinate equals the probe, compare each trailing
word in encounter order and stop before the first equal word. On a completed
peer group retain the signed minimum and maximum, the greatest trailing value
strictly below the probe and the least trailing value strictly above it.
Emit zero or one extrema pair per strict side into the existing checked fold.
The global group minimum below the probe establishes that the lesser side
is populated, and the group maximum above the probe establishes the greater
side. An extreme alone therefore never denotes an unobserved sentinel.

A matching row discards the private proof, always charging the exact prefix
through that row. Equal first values do not imply sorted trailing values.
For K peers the walk still makes K exact trailing comparisons and zero new
reads, but needs at most two tuple-gap and component-box joins instead of K.
Retain O(1) scratch. Keep the existing four-lane fold for strict leading
coordinates. Exercise both trailing sides interleaved with signed extremes
and a late omitted key under both sufficient and short budgets.

## Physical-only successor of a checked negative scan [I]

Before a nonempty [credit publication](v3-page-reclamation.md), the writer
retains a borrow of the current immutable SQL owner under both gates. The
storage census proves that each newly overwritten address is unreachable
from that complete owner. A successful reclamation copies its exact catalog
reference and all reachable table references. Only here the SQL owner may
issue an equivalent fresh witness for the next physical generation, before
the prepared publication becomes visible. The proof covers consecutive
generations of one identity with exact predecessor linkage and equal
incarnation-qualified catalog roots. Inspect at most four completed proofs
on this owner's shared ring. The complete recovered relations from an
[explicit audit](v3-current-content-verification.md) can retain their
equivalent absence scope under the same exact owner transition. Require the exact old generation and live
control block and object before rebinding the weak owner and generation.
Do not transfer point pages, table bindings, construction admissions or
cursors. File exclusion excludes loaned native caches throughout. Neither
allocation nor a fallible lock acquisition may follow physical acknowledgement.
Single-lane files can use the same bounded ring. Optional allocation failure
retains ordinary local operation.

Missing evidence, a new file handle, unrelated equal descriptors, an SQL edit,
an error, a skipped census or a zero-credit result has no such transition.
Rebinding still validates the current typed index first and debits the same
checked visit, byte and read budgets after a negative probe. An old retained
reader cannot adopt this proof in reverse. No evidence is persisted. Cost
beyond physical reclamation is constant with four slots independent of row
and worker counts. Exercise a nonempty physical publication with a fault
on the census-only directory, then require a fresh authoritative traversal
after reopen and an exact new hit after changing the key set.

## Complete omissions in retained tables during direct DML [I]

Refinement of GFS-STORAGE-001 and GFS-TX-001. A directory walk can teach
one bounded shared negative interval. An application audit, a lane's point,
a partial scan and a construction retain their existing narrower lifetime.
The normal physical-only handoff above remains independent.

* Initially there is no one-table authority. Only the private direct append,
  bounded schema UPDATE or direct DELETE writer that calls the single-table
  catalog finisher may identify its sole changed existing TableId. That
  writer copies every other qualified name and descriptor reference from
  its checked input. No overlay, schema addition, general plan, failed plan
  or placement change supplies that authority.
* Before transport, require the catalog plan's registered current predecessor,
  exact base, serialized SQL writer and exclusive read gate. Hold only a weak
  owner across the physical call. A conflict, definite rejection or poisoned
  file cannot touch any absence witness. During checked transfer additional
  readers can complete or evict proofs under the existing ring mutex.
* After acknowledgement under the reacquired exclusive gate, require exact
  registered successor, predecessor identity, consecutive generation and
  previous root, and match the original registered control block and object.
  Only completed shared proofs for a different TableId may exchange their
  epoch and generation. Neither audit evidence nor an absence in the written
  table travels this way. The unrelated table retains its exact schema,
  immutable page references including birth, logical and placement revisions,
  live set, key order and physical incidence. Unchanged paths cannot consume
  an allocation credit for a reachable page.
* Every consumer still binds the new schema, checks the entire actual table
  descriptor and budget, probes the actual index and verifies health. Apply
  the original conservative gap debit. A pinned earlier reader never borrows
  successor evidence. Never persist proof data or grant independent write
  authority. Readers with a later or stale binding, including a late learner
  under a pinned epoch, retain ordinary checked admission.
* A missing ring or failed owner guard does nothing. Inspect at most four
  entries after exclusive reacquisition. No cache mutex, allocation, retry
  or I/O after acknowledgement. Weak references do not retain pages.
  Two ownership lookups in the sorted epoch registry add O(log(E + 1))
  time for E registered owners. The four slots need O(1) time and space.
  A decline still pays the original point
  probe and potentially O(N) reached row checks on the next miss.
* Review unrelated append, DELETE and UPDATE, same-table key insertion into
  an old gap, two successive unrelated publications, mixed lanes and older
  snapshots, exact and tighter budgets, role rejection, absent index member,
  indeterminate transfer, audit expiry and reopen. Physical fault obligations
  on the ordinary reached path remain in force. Native verification pending.
