# V3 paged table row source

- Status [I] checked row source for a retained append-only epoch.
- Requirement GFS-FINAL-PAGED-HTAP-001.
- Composition [checked row directory](v3-row-cursor.md), [typed row values](v3-row-values.md),
  [SQL catalog recovery](v3-sql-catalog-recovery.md) and [root epochs](v3-root-epochs.md).

The source binds one canonical table name under a retained immutable V3
root. A successful step owns one decoded live row in increasing RowId
order. Tombstones consume directory visits and emit no row. The schema
and snapshot identity remain the same for every step. NULL, native scalar
domains and overflow values use the common typed row reader.

| State and guard | Action | Result |
| --- | --- | --- |
| Bind an append-only epoch and a canonical name | Check catalog identity, name tree, descriptor, schema and the qualified references. Charge each page read. | Bound schema and row directory, or the first binding error. Binding visits catalog metadata. |
| Active, another live locator is available | Charge directory visits in encounter order and qualify the page, slot, RowId and version. Decode and own its exact values, then admit the row, cells and measured resident bytes before emitting it. | The next complete row. |
| Fresh bound source, a caller needs only an unfiltered count | Walk the same checked live locators, admit each row and its schema width against the row/cell limits, then apply the same directory end witnesses. | One exact live-directory count. The source reaches end. |
| Fresh native source, terminal scalar COUNT star, identical acknowledged dense construction owner and sufficient directory, manifest, visit, row and cell allowances | Use the complete construction's live cardinality. The canonical construction emits exactly one locator per live row, has no tombstones, and supplies the placement and key-index end witnesses. Check current file health before reuse. | The ordinary completed cardinality for the terminal SQL evaluator. The private cursor remains unused and is released at statement completion. |
| Fresh bound source and the selected column has a nonempty unary BIGINT or TEXT index | Expose the primary column and the checked RowId high water for the caller's admission. An admitted point probe uses an argument of the exact key type and the existing checked comparator and index/directory/record witness under the same epoch and page budget. A native file cursor checks the file's health and settles the recorded metadata charge before borrowing its qualified binding. A callback cursor repeats metadata binding through its reader. | One owning hit, or an index miss that requires directory confirmation. |
| Index miss | Visit checked rows in directory order under the remaining page budget. Check the same typed key in each row. Reject the first reached failure or a row with an unindexed matching key. | Confirmed absence at directory end or terminal rejection. |
| Indexed TEXT miss on a fresh native SELECT cursor | After the ordinary index probe, admit a retained open interval only if the query key, exact epoch owner and table, row-byte and visit allowances, and remaining page allowance agree with its directory witness. Settle the recorded page requests. | The directory confirms absence through a previous successful traversal. An unavailable witness or a tighter allowance takes the ordinary directory path. |
| Indexed BIGINT-pair miss under an exact retained native binding | After the checked tuple index probe, admit a strictly containing interval learned by a complete authoritative directory scan with unchanged row-visit and row byte allowances and sufficient remaining page requests. Settle the prior directory charge. | Confirmed absence, or ordinary directory confirmation if the proof cannot admit this query. |
| Active, directory exhausted | Check available table witnesses, including the consolidated prefix and unary index presence. Release traversal scratch. | End. Later calls return end. |
| First failure | Return the selected binding, page, slot, format or capacity diagnostic and stop before visiting another row. | Terminal rejection. Later calls return closed. |

Any caller-provided page reader remains valid for the source's lifetime and
fills a complete scratch image or returns an error. File callers must keep
the file alive and retain shared read or exclusive file authority. Every referenced page stays within
the retained epoch and outside its reserved credits before the callback
runs. A page cache can grant a borrow only under the same retained identity,
reference birth and expected role. Records share the checked scratch row
page while their locators name it. The view and overflow scratch never
escape. The emitted row owns the values used by its caller.

The source verifies reached table structure and records. The counting mode
checks each reached locator's record reference, RowId and version against
the same bounds. It uses no value bytes, so record role, record slot,
payload and overflow errors remain deferred to operations reaching those
pages. Whole-catalog uniqueness, global capacity and untouched descendant
checks belong to the full admission/scrub path. An owning SQL result may
accumulate a prefix privately and must discard it when any later step
rejects. A caller that terminates early has checked exactly its visited
prefix.
An indexed hit checks the typed equality again in its reached record. A
miss requires a directory witness for an unscrubbed epoch and may traverse
every live row. Unvisited index and directory slots
remain deferred. The RowId high water includes
erased and skipped identities. A caller's execution proof can use it
only as an upper bound on the number of logical rows, within the caller's
work budget. A null index root retains the directory route.

A terminal count may also use the [dense native construction witness](v3-paged-ordered-and-aggregate-select.md#dense-native-construction-witness).
The canonical directory has one entry for each live row, nonempty leaves
and at least two children in each branch. For N admitted rows it therefore
has at most 2N-1 pages. The ordinary count also reads one manifest in the
pure consolidated layout. Admit the conservative bound of 2N page reads
after metadata binding, N directory visits and the complete row and cell
extent. The published witness establishes placement, locator ownership,
index presence and the manifest through the same complete canonical plan.
File health and the exact registered epoch, schema and descriptor are
required again. If any guard declines, execute the original count to
preserve the first failure and the ordinary traversal's accounting.
This terminal query has no subsequent cursor traversal or dependent page
charge. The checked count API, replaying aggregates and JOIN consumers
continue to walk the directory with the original budget. For N rows,
the terminal witness costs O(1) time and space and zero directory or
manifest reads after binding. It has no row-payload byte requirement.
An unavailable witness adds only bounded admission work to the ordinary
O(N) count. The proof relies on the registered native owner's unchanged
content and follows the same physical I/O fault boundary as other native
proof reuse.

A native file cursor retains the successful descriptor, schema and key
ordinal under its exact append-only epoch. The recorded metadata charge is
the number of checked page requests made during binding, including any
schema-backed name comparisons. Rewind preserves both the binding and the
remaining page allowance. A probe reserves the same metadata charge as the
ordinary path. Zero allowance rejects before consulting the file. With
nonzero allowance the file's current health is checked before a shortened
charge can reject. A successful charge reuses the already validated metadata
of the retained epoch and starts physical reads at the primary index. The
same checked point path resolves the reached index, directory, row payload
and stored key. A caller-provided page reader retains its full callback
sequence and first failure behavior.

## Reusable native SELECT binding

Each admitted [SELECT lane](v3-concurrent-select.md) may keep four checked
bindings. A binding is admitted by successful ordinary cursor open.
It owns the decoded table and schema, the derived column facts and an
immutable SQL column lookup. It records the effective schema allowance and
the number of metadata page requests. The canonical table name is the one
verified during that binding. Reuse requires the exact RootEpoch owner,
object and generation. These checks cover an internal alias that shares
a control block and an address that is later reused. An entry does not
keep the file or epoch alive. The statement cursor owns its own epoch
and shares the selected immutable binding for its lifetime.

| State and guard | Action | Result |
| --- | --- | --- |
| Open, ordinary input, file and append-only root admission succeeds, matching native entry, the file owns this epoch, schema allowance is identical and the metadata charge fits | Check the file's current health. Settle the original metadata page requests in the statement allowance without rereading those immutable pages. Adopt the checked binding, then run ordinary directory initialization with the current visit allowance. | Fresh cursor or the first required health or cursor-initialization error. |
| Open, absent or incompatible entry, foreign owner or not enough allowance | Run the ordinary checked metadata reads and directory initialization. | Ordinary success or first diagnostic, including zero and partial page budgets. |
| Successful ordinary selective binding, at most 128 columns and at most 16 KiB of admitted name bytes, exact registered epoch owner | Prepare the shared metadata privately and install it in the next slot after preparation succeeds. | Future SELECT can reuse the proof. Allocation failure leaves the ordinary cursor available. |
| Successful directory initialization | Bind SQL parameters, predicates and output for this call. | Reuse has no authority over SQL admission, projection or any data page. |

The record reader, directory, byte and row counters, and all query state
start fresh for every cursor. Native primary probes still settle the
second recorded metadata charge before their checked index path. A
callback reader keeps its original read sequence. The binding assumes
immutability of already checked pages under that native file and epoch,
as for the existing verified windows and negative gaps. Any required
data page is checked on demand and a poisoned file rejects before reuse.
Changing generation, reopening, or using the same numeric coordinates in
another file requires its own authority.
An internal alias with a different epoch control block can use the
ordinary reader under its caller's lifetime precondition. It cannot
publish binding evidence. The registry checks this on retention by a
logarithmic search over its bounded sorted generations.
Native cursor reads dispatch through the existing file borrow and epoch
owner after ordinary request admission. Callback cursors retain their
reader. This avoids creating a second native epoch owner in a callback.

The table cursor allocates its private row-record reader and page scratch
on the first reached row-record locator, after the directory and placement
checks. A binding, terminal directory count, segment-only scan or indexed
point/cache hit that never visits a record through the cursor needs no
such allocation. A successfully allocated reader retains the same single
checked page across consecutive record locators and rewinds of the exact
epoch. A failed allocation closes the active cursor through the ordinary
resource-error boundary before any new row page is read. No row bytes or
views are retained by a cursor before it has demanded a record. Semantic
limits and read/diagnostic ordering for reached pages remain unchanged.
The scratch bound is one fixed-size page and constant reader state, with
no additional I/O or asymptotic work after its first allocation.

For M metadata page requests and C decoded columns with B name bytes,
the ordinary open keeps its existing traversal cost. A replacement adds
O(C + B) bounded preparation for the shared SQL columns after binding.
A reuse compares at most four canonical names and exact owner tokens,
shares the binding in constant space and performs no metadata page I/O
or schema decoding. The initial directory setup, exact SQL binding and
data work remain. The entry and statement borrow have O(C + B) retained
space per distinct admitted binding, plus the bounded point witness below.
Verify pointer sharing and bounded replacement, exact and insufficient
requests, changed schema allowances, poisoned or foreign file authority,
pinned and new epochs, and ordinary indexed hit and miss outcomes.

### Checked BIGINT point hits

Each registered native binding can retain up to two successful indexed hits on a
unary non-null BIGINT primary key in a schema of at most 32 non-null BIGINT
columns. The witness stores the exact signed key, the checked RowId and
segment location, the observed data page requests, and a fixed array of
integer cells. The binding already identifies the actual file-issued epoch,
descriptor and schema. Its lane owner serializes both the cursor and this
optional witness. No page image or additional epoch owner is retained.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Fresh native indexed lookup after ordinary health and metadata admission, exact matching key, sufficient page and row-byte allowances | Search the two fixed slots, select the exact matching witness, mark the other slot as the next replacement, debit the previously checked data page requests and copy the fixed-width cells into an independent result owner. | The ordinary checked hit with the same RowId/location and logical allowance. |
| Witness unavailable or either allowance is insufficient | Follow the ordinary point reader, including its original diagnostic order and absence check. | The ordinary hit, confirmed miss or first rejection. |
| Successful ordinary indexed BIGINT hit under an eligible binding after lookup declines to reuse | If the same key is already retained, replace that slot; otherwise replace the next slot (initially slot zero). Record the actual data requests and returned location and cells, and mark the other slot as next replacement. | A checked read witness for the matching immutable binding, with the most recently accepted other key retained when capacity permits. |

The admitted row stream contains exactly nine bytes per non-null BIGINT
cell. Its width fits the inline codec, and the same byte count is charged
by the consolidated fixed-width point reader. A smaller byte allowance
therefore declines the fast path. Rejection, file poisoning, changes of
epoch, schema, table or key, and callback readers retain their original
checks. A hit copies its cells in O(C) time and space and issues no data
page I/O. A declined attempt is constant time before the ordinary index
and directory traversal. The bounded two-slot recency rule requires at most
two comparisons, one slot index change and no growing allocation. An
alternating frequently used key remains retained across new successful
reads of other keys provided that it is reached again between replacements.
Retention costs at most twice 32 signed cells plus two fixed-size locations
and request counts and one recency coordinate per admitted binding. Index
misses, allowance rejections and rejected physical reads leave both values
and their recency unchanged. Releasing a statement or replacing a binding never
changes previously returned owning rows.

### Bounded native point-page memo

An admitted SELECT lane may retain previously reached envelope-checked
pages for ordinary native nonnullable BIGINT point lookups after repeated
distinct keys establish reuse. The memo holds one active exact binding,
registered epoch and table descriptor, with no
strong epoch pin. It belongs to the lane's binding-cache owner, independently
of its four schema bindings. Each cursor retains the memo's owner through
use, and the lane or exclusive file authority prevents overlapping mutation
of that memo. Other readers use disjoint lane owners.

The envelope-only slots admit the table's row-directory root and segment
manifest, two recent column-directory pages, and three
recent column-block pages when the bound schema has at most three columns.
Only reached pages of the expected kind can enter these slots. Page images
are acquired lazily, after their native checked read. There is no shared
file cache mutation. This scope targets the common repeated root and segment
tile requests without retaining an entire index, segment or table.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Native binding has no two distinct completed retained point hits and the lane owns no memo | Retain only the existing checked point slots. Use the ordinary binding and physical point read. A later binding of the same entry with both distinct point slots filled can optionally create the fixed memo owner. | Cold and repeated single-key reads incur no point-page owner or image allocation. The initial distinct pair can complete through ordinary reads. |
| Eligible native point lookup, existing lane memo, at least one completed point hit on this exact binding and requested key absent from both retained slots | Require the memo's exact weak binding control block and object, epoch control block and object, table descriptor and schema width. On change invalidate the slot references, keeping only the bounded scratch allocation for later use. | Empty or matching point-page memo. A retained key whose cached allowance declines, an unwarmed binding, callback readers and ineligible shapes retain ordinary physical reads. |
| Reached point page in ordinary traversal | Settle the original point-reader reference and request guard, then the cursor's original content and allowance guard. For a matching admitted role, reference and exact memo owner, copy the prior checked page envelope bytes into the current caller-owned page scratch. The ordinary downstream index, directory, manifest, witness and column block checks still run with their original coordinates, including stored-key and row-byte admission. | Same logical requests and same reached body validation; only a repeated native envelope read is omitted. |
| No matching memo slot | Use the ordinary `File::read_snapshot_page` admission and checked transfer. If it succeeds, optionally allocate or reuse one fixed image slot in the corresponding role partition, copy the checked envelope and record the slot as provisional. Promote a reached slot within that bounded partition. | Original checked transfer or first error. Optional retention allocation failure leaves the successful transfer available. |
| Complete ordinary bound point hit with matching stored key and admitted row | Finalize newly reached slots. | Reusable envelope evidence under the same registered owner. |
| Point miss, rejected page, incomplete row or failed operation | Discard provisional references. Keep the existing ordinary absence confirmation and error path. | No newly reusable evidence derived from a failed or incomplete lookup. |

All ordinary logical page requests are debited before memo access. The
shared file authority keeps health and the checked epoch registry stable
through the statement. Every reused image was previously checked under
that exact file owner, immutable epoch and role; numeric coordinates alone
cannot grant authority. The inherited immutable-owner physical reread
qualification is the same as for the checked point hit: a physical I/O
fault occurring only on an omitted reread of unchanged admitted content
is outside that witness invariant. Semantic page validation and all
private result admission still occur on each reached use. The memo never
grants authority to unverified callback bytes or a reopened owner.

For P admitted SELECT lanes and B fixed page bytes, optional envelope memo
storage is at most 7PB, or 1.75 MiB at sixteen lanes and 16 KiB pages. Together
with the four typed index frames described below, the fixed maximum is
11PB, or 2.75 MiB at sixteen lanes. A lane that has reached only row storage
uses at most one envelope memo image. No additional
registry slots or retained row owners are needed. Each request adds a
bounded role selection and at most three slot comparisons; reuse copies
one page, the same payload extent as the ordinary checked file copy.
An uncached request on the admitted varying-key route has unchanged native
I/O and at most one extra bounded retained page copy. The two-slot point
history suffices for admission, keeping observation constant in space and
work. The BIGINT envelope memo owner is optional until the distinct pair is established;
its owning references survive cursor lifetime without creating another
memo per binding. Repeated retained keys never enter this page memo, even
when their tighter allowance forces a fresh ordinary point traversal.
A failed operation leaves ordinary cursor
and result rejection behavior intact. Qualification must cover changing
keys, eviction, short page and row allowances, distinct owners, row and
segment placement, and concurrent lanes with the same statement oracle.

For an all-`BIGINT NOT NULL` schema within the inline codec width, a
miss witness can decode the checked row into one reusable native span.
The existing codec verifies the complete inline prefix, length, byte
budget and tags in column order. Each admitted BIGINT payload has a valid
value for every bit pattern. Apply the same row, cell and resident byte
limits before comparing the key. If the codec declines an individual
record, the ordinary decoder on that same record determines its values or
first diagnostic before the cursor advances. This branch changes neither
directory order nor page charges. The reusable span is bounded by the
inline row width and publishes no value to the caller.

For directory height `H`, visited locators `L` and bytes `B` read and
decoded, the source works in bounded path space with time linear in the
visited page bytes, locator checks and emitted cell payload. The directory
cursor retains at most `H + 1` page frames. The table source retains one
record page, schema ownership and the space to decode one row plus its
overflow carrier. Counting takes time linear in the directory pages and
locators visited with no decoded row allocation and no I/O beyond binding
and directory pages. All binding, directory, record and overflow requests
share one decrementing page budget. Repeated pages are charged when
requested or when settling the native point binding. Consecutive locators
within one record page reuse its check. For `M` binding page requests, a
native point probe after binding avoids `M` physical metadata requests and
the repeated metadata decoding with constant auxiliary space. A probe
follows one checked index path, plus a checked directory path and one
decoded record on a hit. Miss
confirmation adds the worst-case cost of a full checked directory scan
while retaining only one decoded row.
The source provides no logical-rank seek. Sparse RowIds and tombstones
make the table's RowId high water unsuitable as a live row count.

### Checked inline primary-index node reuse

The logical index operation remains a checked root-to-leaf descent for
the bound unary key. A reached node admits its envelope, exact table,
schema and key binding, every packed slot and key in node order, then
the parent's height and fences before searching its typed keys. A hit
still resolves the exact live directory entry and row and compares the
stored key. An index miss still requires the ordinary absence proof.
The complete observed TEXT range retains its own independent speculative
allowance and ordinary scan fallback. No index evidence alone authorizes
omitting a row check or the range source's logical charges.

| State and guard | Action | Result |
| --- | --- | --- |
| Native retained bound point or speculative observed TEXT range | Choose the native typed node opening strategy. Debit every reached page using the existing reference and allowance checks. Read and verify the envelope once under the registered epoch, then call the same node body validator as the generic reader. | Original node or reached failure, without repeated envelope decoding. Generic callbacks retain the ordinary full validator. |
| Exact memo owner and inline-only retained node | Require the exact binding and epoch control blocks and objects, table descriptor, schema and unary key binding. Use its fully checked immutable borrowed view after the same admitted logical request. | Skip the repeated page transfer and node-body validation. Height, fences and typed search still execute in their original order. |
| Reached node with no retained view | Read through the typed opener, optionally into a lane-owned frame. Retain the checked view provisionally only when all keys are inline. External-key nodes use their ordinary validation and every overflow read on each reached use. Allocation of an optional frame can decline into caller scratch. | Fully checked node lending bytes until the next node open, or ordinary failure. |
| Complete admitted point hit, confirmed absence or accepted observed interval | Commit the newly verified inline views after the original row, key, extent, absence and interval checks. | Reusable immutable page evidence under the same registered owner. |
| Failed point, unconfirmed miss, rejected interval or changed owner | Forget provisional views. On owner change invalidate every view while retaining only the bounded scratch allocation. | No newly reusable evidence derived from a failed or incomplete traversal. Other ordinary failure and absence controls remain authoritative. |

At most four native typed index frames per lane are reserved lazily, one
for the exact primary root and three for recent checked nodes. The existing
BIGINT envelope memo retains its independent directory and segment partitions
and no longer needs a raw index-root slot when using the typed node view.
The typed view borrows the frame's immutable allocation. Moving its explicit
owner between bounded replacement slots preserves the borrowed address.
The traversal copies each parent fence before opening the next node, so
no view outlives a possible replacement. The memo retains weak owner
coordinates and no additional root epoch pin. External-key nodes cannot be
retained because checking their key order can itself consume reached overflow
reads. The generic callback route has no cached node authority.

For an index of height H, with P bytes and at most S slots per reached
node, cold point-index work includes O(H·P) envelope and complete ordered
slot validation plus key-byte comparisons and O(H log S) search
comparisons. A fully checked cached path retains O(H log S) search
comparisons and edge checks, including the actual key comparison byte
cost, which is the ordinary comparison-based lookup bound for arbitrary
ordered keys. The lane retains O(P) extra fixed space and at most four
independent page images. A fragmented or adversarial path wider than
the memo capacity falls to the original bounded cold cost without a
second scan. The row, directory, overflow and result costs retain their
separate original bounds. An observed TEXT interval may use the same
memo for its two endpoint index paths and retains the original bounded
speculative read allowance and row slice. A failed speculative attempt
discards its new evidence and incurs the same complete checked fallback.

Exercise exact native and callback results, binary short TEXT including
empty and embedded-zero keys, different keys and eviction, external keys,
poisoned or changed epoch, reduced page allowances, late directory and
row failures, and speculative interval rejection. Retained inline nodes
must keep their byte owners stable through move, repeated lookup and
range/point alternation. Native measurement separately compares cold
and retained point, short ordered window, misses and RSS against the
ordinary prior source.

### Unary projected BIGINT read and counted directory traversal

When a regular prepared projection selects exactly one source ordinal
and the complete schema is nonnullable BIGINT, a caller may supply one
native signed cell as its destination. This uses the same projected
reader state and the same record/segment selection, rather than a new
storage operator.

| State and guard | Action | Result |
| --- | --- | --- |
| Fresh or active, one prepared nonnullable lane | Visit the same next locator. For an inline record, apply the existing complete stream shape, byte and tag validation and read the selected signed cell. If that codec declines, run the ordinary full record decoder on the same record. For a segment locator, match its row witness, then bind and read the same selected column tile. | The one checked native cell after the original row, cell and resident byte charges. It is usable only on a successful step. |
| End or reject | Settle the projected scan counters and release traversal scratch at the same boundary as the owning projected row reader. | Native and owning projection steps provide the same completion witness, including on an ordinary replay after rewind. |
| Fresh count consumer | Visit a checked directory leaf in encounter order. After every live locator, synchronously apply the same table placement, manifest and row/cell checks before the traversal can visit a subsequent entry. | Count each admitted live row, charge tombstones, and apply the original end witnesses. A failed admission closes the cursor before another visit or page request. |

The unary transfer shares projection admission and has the same page
requests, locator checks and first corruption or budget failure. NULL is
excluded by the schema and the existing record and block checks. No value
from an invalidated row is exposed. With R live rows, C source columns
and P reached pages, the typed destination adds constant scratch and
removes one per-row Value construction and owning-row transfer. The inline
path still checks R × C tags and reads the single requested payload per
row. The declined inline path preserves ordinary O(RC) decode work and
the original remaining extent. For a counted traversal the callback
borrows only one live locator; the same checked leaf traversal avoids
repeated outer cursor/optional handoff without changing O(P + R) work,
page I/O, O(H) directory frame space, or the absence of value reads.
No callback may reenter the cursor or mutate the borrowed epoch.

A terminal consumer can request a conservative prefix replay allowance
proof after completing its first prepared single-lane BIGINT scan. The
cursor counts actual projected rows and certifies completion only when
every admitted row used a prepared projected reader. Callback owners, mixed nonprojected reader use,
rewound, incomplete or rejected cursors cannot provide the proof. The
native file registry confirms the exact epoch owner. Starting with the
first cursor's initial page allowance, compute its reached requests by
subtraction. This includes binding and the complete row directory and
record traversal, and bounds the repeated prefix of the directory and
record requests. The record cache contains one page, so an initially
retained page cannot increase the misses of that prefix. Overflow value
requests remain deterministic and uncached. For the segment prefix add
the independent unary segment page bound, including at most two terminal
requests per reached tile and the maximum directory depth per request.
The complete first scan has already checked increasing segment ordinals.
The sum must fit the remaining page allowance. Declining this
conservative bound leaves the cursor and its budget unchanged. The
[terminal aggregate fold](v3-paged-ordered-and-aggregate-select.md)
also checks membership, work and output obligations at their existing
boundaries before reusing a subtotal.

Verify zero record reads at bind, exact decoded row order and values over
sparse identities and overflow, exact counts without row or overflow reads
even with tombstones or corrupt later record slots, bounded budgets before
callback, rejection at the first bad slot, and end and rejection behavior
on subsequent calls. Compare hit, miss and first reached witness failure
through the unary index, including a non-first key column and sparse RowIds.
Compare earlier and later epochs as immutable root views and verify that
the copying file reader's contracts remain unchanged. Compare native and
callback cursors at the exact page allowance and at cuts inside the metadata
and data requests, with a second lookup after rewinding the same binding.

## Checked TEXT gaps

An immutable row-backed schema with a null segment manifest, including a
logically consolidated row-only table, may admit the borrowed inline TEXT strategy in
[typed row values](v3-row-values.md). On a miss, the first traversal checks
each reached record carrier, all tags and the original decode budget. A
successful view settles the ordinary row, cell and resident byte charges
before comparing the binary key or tightening the candidate gap. A declined
view uses the ordinary checked owning decoder on that record. In both
cases an omitted live key rejects at its ordinary encounter position.
This changes neither physical requests nor proof publication. The scan
avoids boxing inline cells on the admitted shape, including on an omitted
key, and retains the original directory bound. Each TEXT comparison is
bounded by the shorter compared length and each retained endpoint by the
existing gap limit.

For a selected inline TEXT ordinal, the cursor can also lend the completely
checked value synchronously to a result-returning residual matcher. If the
shape, carrier, decoded-byte or ordinary catalog admission declines, the
ordinary owning decoder and its first error remain authoritative. After the
complete checked inline row and the original row/cell/catalog extent fit,
the cursor settles those admissions before invoking the matcher. Reached
matching output is materialized by the ordinary typed record decoder using
the same row owner and original byte allowance, without settling a second
catalog debit. A matcher rejection also reaches this owning decode before
returning the matcher diagnostic, so a row allocation failure retains its
ordinary precedence. On successful exclusion, no row/string allocations
are needed. A fallback row always completes ordinary decoding and admission
before the matcher. The matcher cannot retain the borrowed view; any error
rejects the cursor and prevents later records from reaching the statement.
An active primary-order observation can borrow only its own primary TEXT
ordinal; a different requested lane uses owning decode so the primary
observation still reads its actual key. No new retained data, physical
requests or logical row/cell/byte allowances are introduced. A failed view
costs at most the bounded complete inline check followed by ordinary decode.

The file's scalar SELECT cache can retain four open intervals over the unary
TEXT key. Each interval comes from a successful directory confirmation after
an ordinary index miss. The cursor proves the nearest live lower and upper
keys by comparing each decoded key in binary byte order. The absence of an
endpoint allows the interval to extend to infinity in that direction. A match
in the directory still rejects as an omitted live key. Prior to reaching the
end, the candidate interval is private and authorizes no lookup.

The probe and retained endpoints each use at most 64 bytes with a separate
length. The cursor declines retention if a nearer endpoint would exceed that
bound. Comparisons include embedded zero bytes. Each admitted SELECT lane
owns a fixed number of interval slots. Each witness identifies its
exact native epoch owner through a weak reference and carries its table ID.
The weak reference lets the file and epoch release their own resources. The same epoch
qualifies the catalog binding, index, locator sequence and stored bytes.
Reopen or another epoch requires its own witness, including for a new snapshot
that retains identical logical rows.

Only a first statement-local traversal on a native file cursor uses the
witness. Catalog admission and the index probe still happen in their
ordinary order. The directory check charged on the learning call includes
every reached page request under that cursor's ordinary budget. Subsequent
probes reuse it only for the same row-byte and locator-visit limits and with
enough remaining page requests after their own index path. A tighter page
allowance invokes the directory reader to preserve its first error. On a hit
the cursor releases the traversal as it does after ordinary confirmation. The
SQL executor installs a candidate after successful result staging and the
final parameter check. The candidate describes the checked immutable source.
The empty result owns no row payload and needs no result page writes during
publication. The witness carries no result rows, columns or parameter values.

The directory may contain a key that the index omits outside a proven
interval. Each later probe must therefore still use the checked index path.
An omitted matching row outside the interval still needs ordinary
confirmation. The existing hit path reads and validates the reached row.
A fixed-cap lookup compares at most four intervals with at most 64 bytes per
endpoint. A learned gap uses constant retained memory and `O(R)` bounded
comparisons after decoding `R` reached rows, with no additional I/O or
allocation. An admitted reuse removes the complete directory scan while
keeping its logical page charge. Cold and fragmented cases retain their
original read bounds.
