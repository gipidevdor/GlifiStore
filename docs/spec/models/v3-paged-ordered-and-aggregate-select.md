# Ordered and aggregate SELECT over V3 pages

- Status [I] implemented.
- Requirements GFS-SQL-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [checked V3 table source](v3-paged-table-read.md),
  [scalar SELECT](v3-paged-select-execution.md) and
  [ordered SELECT results](select-ordering.md).

The paged source supplies a single named table in live RowId order.
The existing SQL binder resolves aliases, scalar expressions, aggregates,
sort keys and pagination before the first row is requested. The same
cursor and owning epoch remain active through the operation, including
any restarted traversal.

| State and guard | Action | Result |
| --- | --- | --- |
| Bind an ordered or distinct scalar SELECT | Prepare names, predicates, projections, order and pagination. If FETCH is zero, return its prepared columns after the final parameter check. | Admitted shape or first SQL preparation error. |
| Streaming scalar, selected row | Preserve predicate, window and projection order. OFFSET skips eligible rows before projection. For DISTINCT, compare candidates before accepting a new owning row. | The ordinary checked row, cell, byte and work limits apply at each admission. |
| Ordered scalar, selected row | Evaluate and admit every projected candidate even when its position will fall outside OFFSET/FETCH. Use existing comparison and slicing on the bounded projection candidates. | The same reached projection failures, comparison work and ordered result as the ordinary scalar path. The source retains one row at a time. |
| Bound direct nonnullable BIGINT range with one ORDER BY on the same unary primary key | Reuse a completed small resident window only when the file owner, retained anchor, catalog, table identity, signed endpoints, direction, projection ordinals, OFFSET and FETCH agree. Charge the retained ordinary statement work and construct fresh result owners. | The exact original sequence with fresh labels. A miss takes the ordinary ordered scalar route. |
| Global aggregate, WHERE present | Evaluate all WHERE predicates in encounter order and record live ordinals in a bounded membership bitmap. This is the only WHERE pass. | One checked group count and its exact admission order. |
| Global aggregate, WHERE absent | Count live directory locators. | One group count. Payload work begins when an evaluated aggregate needs its member cells. |
| Bound scalar COUNT star, sole projection and no filter, grouping keys, HAVING, ranking, DISTINCT or ordering | Borrow a completed count only for the same file owner, retained anchor, catalog and table identity. On a miss, run the ordinary complete directory count. Evaluate the original aggregate and result window. | A freshly owned result, including zero and an empty sliced result. Only successful SQL completion can retain the checked cardinality. |
| Aggregate or HAVING demands values | Restart the checked cursor over the same epoch for that expression. Visit members in encounter order and use the ordinary scalar expression and aggregate fold. COUNT star and admitted nonnullable direct counts use group cardinality. | One aggregate result, NULL or the first required expression or storage error. |
| An evaluated direct BIGINT SUM first demands its column | Resolve the bound ordinal once. On the existing membership replay, charge both the member and expression steps before borrowing each cell. Ignore NULL and add only present integers in encounter order with checked addition. | The same read, NULL result, overflow prefix and exact work boundary as the ordinary fold. |
| A direct BIGINT SUM already succeeded for this group and source column | Reuse the exact typed value and charge the full original logical fold. The first fold must complete against the checked cursor and membership before its value enters the cache. | The same value or the ordinary logical work limit. A different column still performs its own checked fold in expression order. |
| Sole direct nonnullable BIGINT SUM, bound unary BIGINT filter on the same column, plain global group and no result window | Reuse a completed group witness for the same file owner, retained anchor, catalog, table, original column ordinal, normalized comparison and bound signed operand. Charge the retained WHERE pass work and let the ordinary direct SUM evaluator charge its retained fold work. | One newly staged scalar row with the current projection label and ordinary group semantics. A miss runs the complete checked membership scan and establishes the fold by checked replay or the proven terminal fold below. |
| Native direct filtered SUM miss with one compact BIGINT lane | During the ordinary membership pass, privately accumulate the selected signed values while every prefix fits. Establish a successful complete source pass and sufficient replay page allowance. At the original SUM fold boundary, check the exact fold work fits and read the membership words in their original order. | On proof, reuse the private subtotal. On an arithmetic or allowance proof rejection, the unchanged replay determines the first error. |
| ROW_NUMBER with an empty window specification | Admit all filtered ordinals against the ordinary window cap before evaluating projections. Charge one rank cell per selection. Replay the checked members and derive ROW_NUMBER from their sequential positions. An admitted global group uses position one. | Exact ordinary order and rank values without a retained ranking array. |
| Direct BIGINT SUM at ordinary aggregate replay, one already projected dense nonnullable lane, no consolidated source prefix | Borrow one signed scalar as the output of the checked projected cursor. Keep the same membership walk and charge the ordinary fold for each selected ordinal before the checked addition. | Same encounter-order prefixes, first failing source or arithmetic step, logical work and cached fold as the ordinary row owner. |
| Restart | Discard current traversal frames and counters. Keep the table, schema, epoch, page reader and remaining statement page allowance. A rejected cursor remains closed. | The next visit begins at the original directory root, with the original per-traversal locator cap. |
| Failure | Release the private cursor, bitmap and projected rows without publishing a prefix. | The first reached error. |

Bound rows, result cells and payload bytes using the ordinary result
contract. DISTINCT uses the ordinary index over admitted projected rows.
Sorting uses the same comparator and candidate container as the resident
operator. ORDER BY runs in O(N + K log K) row steps and comparisons before
accounting for per-row scalar work and compared text bytes, where N is the
input and K the admitted projected candidates. If OFFSET discards every
result, projection work still occurs and comparison is skipped. Inputs
remain page-backed. The owning output and ordered candidates are subject
to the existing result buffer limits. [Keyed counts](v3-paged-keyed-count.md)
retain each distinct grouping key and its cardinality. Paged
intermediates for sort, general keyed groups and windows, and joins
have separate acceptance obligations.

## Completed primary-key windows

The admitted predicate is the ordinary bound conjunction of one lower and
one upper limit on the same nonnullable unary BIGINT primary key.
Endpoint inclusivity and operand reversal follow its ordinary binder.
The ORDER BY slot resolves to a direct projection of that key. Its
direction matters and its NULL policy is immaterial for this shape.
Every projected value is a direct BIGINT NOT NULL cell, and all source
columns belong to the same fixed-width domain. DISTINCT, aggregation,
ranking and fallible projection expressions retain the ordinary route.
Neither encounter monotonicity nor a dense key space is assumed.

On a miss, the ordinary cursor completes the full checked read and the
ordinary comparison and slice. Capture the exact remaining work and
copy only the final resident window. No cache entry is published before
final output staging and the parameter-count check succeed. A spilled
ordered input or a window larger than 128 rows or 8192 values declines
retention. Allocation failure during optional retention is ignored.
A hit still requires ordinary parameter validation, checked catalog and
schema binding, a live epoch and ordinary SQL preparation. No storage
error on the initial scan or SQL rejection can publish an entry.
The reader contract treats checked pages under this file owner and
retained epoch as immutable. Closing the file discards all cache
entries. Publishing another generation cannot hit the predecessor's
entry, and a pinned predecessor can continue to use its exact entry.

When the ordinary reader selects every column, the admitted fixed BIGINT
shape can borrow typed scratch for one complete row in schema order.
The checked inline codec decodes all tags and cells. A declined packed
decode uses the ordinary full record decoder. The column segment reads
the same witness and all the same typed lanes in the same order. Check
the original row, cell and bytes bounds before evaluating the bound
predicate. Charge its seven units once per reached row, including a
nonmatching row. Only a matching row needs an owning SQL row for the
ordinary projector and sorter. This adds O(C) bounded scratch, avoids
per-row ownership of nonmatches and keeps the complete original input
read on a miss. A projected-lane cursor retains its own demand order.

For a source with at least eight fixed BIGINT columns, a nonempty interval
of at most 128 signed keys can settle rejection before copying every inline
payload value. Normalize admitted endpoints to inclusive
bounds only after checking signed extremes and the unsigned distance.
The selective inline decoder checks the complete record carrier, extent,
byte budget and every tag before reading the one key lane. All payload
words in this domain encode a valid signed integer. For a checked key
outside the interval, settle the same original full-width row, cell and
byte admissions and advance the same cursor. The caller charges the
original predicate work before advancing again. For a key inside the
interval, decode the complete row while the same record remains borrowed.
A declined selective decode uses the original complete reader, which
retains its first diagnostic. A failure closes the cursor and exposes no
partial output. The same admitted range can use the
[retained nonnullable segment tile](v3-durable-column-segments.md) for a
segment locator. The initial row in each such tile resolves every column
in the ordinary order. Later excluded rows in that tile settle their exact
locator witness and use the checked key without copying the other lanes.
Mixed placement chooses the segment or checked record path for each
locator. Wider intervals and empty normalized ranges retain the original
complete reader.

The selective route preserves the number and order of all storage reads.
For N rows, C source columns and K matching rows, it checks N × C tags,
decodes at most N + K × C payload words on fully inline input and adds
constant key scratch. The valid unary-key domain limits K to 128. Even
with duplicate keys in damaged content, the attempted decode and any
fallback together remain bounded by O(NC). Result admission, encounter
order, comparison count and slice stay with the ordinary operator.

### Complete monotone window witness

A successful dense ordered range can also witness the independent
[relational range](v3-paged-joins.md#reuse-of-complete-ordered-windows)
when the ordinary cache admits the complete ascending unsliced output.
The selective cursor supplies the verified primary key on every successful
step, including a range exclusion. Other output lanes are usable on selection.
The cursor keeps the same locator, row, byte and read admissions.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Prepare an ascending range with zero offset and absent FETCH, an available cache entry and an issued native owner | Borrow the native cursor and track its previous signed key and live count while executing the ordinary range. | A provisional witness for this owner only. |
| Visit a checked row | Require strictly increasing encounter keys. Abandon the witness if the live count extends past a nonempty consolidated prefix. Preserve the existing predicate debit, projection and result admission. | A monotone prefix, or ordinary evaluation without a witness. |
| Complete the ordinary full-source traversal and finish the exact owning result | Retain its complete values, projection ordinals and live count under the existing cache bound. Bind the witness to the registered epoch owner by a weak reference. | A checked interval available for relational reuse, or the ordinary result alone. |
| Reject, slice, expire or encounter an incompatible shape | Release the provisional witness or use the ordinary route. | No newly reusable proof of complete coverage. |

This adds constant scan state and one signed comparison per reached row
while the monotonicity check remains active. It adds constant metadata
to the existing bounded window cache. The existing per-row checks,
encounter order, projection and first SQL failure still govern the full
scan. The weak owner does not prolong the lifetime of a retired root.

### Dense native construction witness

A bounded ascending unsliced range checks for the exact dense native extent
before choosing the ordinary row-decoding strategy. The complete construction
or observed extent can admit any supported nonnullable BIGINT schema of at
most 32 columns. The eight-column threshold above governs only the selective
ordinary decoder. On a declined extent, selected-read failure or insufficient
SQL work, the fresh ordinary cursor retains the existing width admission:
at least eight columns may use the selective bounded decoder, and shorter
schemas keep the complete dense-row traversal and its original logical
charges. The shorter-schema fallback does not begin a selective observation.
A successful direct range on either width can retain the complete monotone
window through the same registered owner and result-admission checks.

A short ascending unsliced unary BIGINT primary-key window can reuse an exact native file's
canonical full-table construction before its first row scan. This witness
is bounded in memory and has no persisted representation. It depends on
the same immutable native owner contract as the retained checked windows.
A reopened file, callback reader, sparse mutation, mixed placement or
unproved predecessor has no construction witness. A successful construction
supplies every row, including every unrequested nonnullable BIGINT cell.
The directory is built for increasing consecutive positive RowIds and the
primary keys are checked consecutively in the signed domain. The full row
writer, column segment writer when applicable, and primary index writer
still complete their ordinary checks before publication.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Full replacement from one exact immutable private row owner, admitted fixed-width BIGINT schema and pure placement | Observe consecutive RowIds and the unary primary while consuming every checked row. Decline the optional proof on inversion, gap, invalid type or overflow. | A provisional witness with complete signed key and RowId extents, schema width and live count. |
| Complete canonical table, index and root plan; durable acknowledgement | Bind the completed witness to the new registered file epoch and the exact table descriptor. Retain at most the fixed number of cache entries. | A reusable checked construction witness. Definite rejection and indeterminate publication install no new proof. |
| Fresh native cursor with the identical owner, table geometry and a short bound interval | Establish ordinary full-source row, cell, byte, visit and checked page-read bounds. Resolve the intersection with the dense key interval using checked distances before any direct data read. Admit a nonempty direct interval on at least 256 live rows and at most one quarter of those rows. | Bounded selected ordinal interval or ordinary traversal if admission declines. |
| Nonempty admitted ordinal interval on the exact native owner | Start a fresh private directory cursor, descend once to the exact first RowId and retain each checked parent frame's next child and the leaf slot. Missing start, rejected edge or exhausted read allowance discards the attempt. | A checked partial traversal, positioned before the first selected directory entry. |
| All selected rows read and checked using the same saved epoch and their expected RowIds and primary values | Advance the private directory cursor in encounter order, with at most the selected number of entry visits. Copy owning rows in increasing encounter order. Settle the original predicate charges for the skipped prefix, each selected row and the skipped suffix. Use the ordinary projector, order, slice and result owner. | Exact result and ordinary logical work. A completed ascending unsliced range can retain the ordinary monotone window witness. |
| Direct read, locator or key mismatch, exhausted private read allowance or allocation failure | Discard private selected rows before committing SQL work and use the fresh ordinary cursor. | Ordinary first reached diagnostic or result. No tentative partial result or work is retained. |

The immutable owner is issued only after the checked canonical image plan
has been acknowledged under the file's serialization lock. The route
rechecks file health and exact ownership and never treats numeric root or
table coordinates alone as sufficient authority. It uses no witness for
foreign or externally supplied callback bytes. Like other native proof
reuse, the skipped bytes do not incur physical rereads; a physical I/O
fault that would occur only on such a reread is outside the invariant of
unchanged admitted content. Reached selected reads keep checked page roles,
fences, locator witnesses and typed decoding. Speculative read failure
re-enters the ordinary route to determine its first checked outcome.

Exact seek has its own cursor transition from a fresh traversal. The
checked branch search chooses the greatest lower fence at most the requested
identity, the leaf search requires an exact slot, and normal child admission
checks incarnation, height, fences and path ownership. On success no entry
has been visited yet. Each subsequent ordinary step checks the selected
entry's RowId, version, location and page authority before its payload. The
first seek can find a tombstone; a dense construction accepts only the expected
live locator at every ordinal. The seek does not establish completeness of a
skipped prefix or suffix on its own. An exact native construction or complete
observed extent and ordinary full-source resource admission justify that skip at the SQL
boundary. The private seek is permitted to return missing without scanning the
other children; read or traversal failure rejects the private cursor. The
consumer stops after the last requested live row and performs no additional
directory advance. No private position, counter or result is reused by the
ordinary cursor on fallback.

A fresh registered binding can also observe a dense range extent during an
ordinary complete unary BIGINT range scan. This evidence is separate from
canonical construction and never grants a directory-only count shortcut or
index consistency authority. A reopened owner initially has no observation.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Fresh, native registered binding, no prior data reads, no canonical construction, pure nonnullable BIGINT schema of at most 32 columns and unary primary range | Start a private empty extent. | Constant observation state with no additional I/O. |
| Ordinary inline dense or checked segment range step succeeds | Observe the checked primary lane even on exclusion, the exact RowId, version and pure placement. Require consecutive signed keys and RowIds, checked per-row version and one observation per admitted row. | Extend the private extent, or irrevocably decline it on a gap, inversion, wrong placement, alternative reader or fallback. |
| Ordinary range scan reaches clean end, including terminal locator checks | Require all rows to have been observed, the pure placement extent to agree, the same native owner and binding, and no rewind. Keep the actual data-page debit, prior row-visit allowance and effective per-row byte allowance. | The binding's optional observed range, under the same serialized owner and at most four retained binding entries. Partial scans and failures install no observation. |
| Another fresh cursor uses the exact binding and has sufficient incumbent budgets | Admit actual recorded data-page debit and at least the preceding visit and row-byte allowances, with ordinary geometry, resource and SQL work checks. | The same selected ordinal interval strategy as construction. Otherwise use ordinary traversal. |

### Projection-qualified dense range extent [I]

Reuse the same registered binding and contiguous signed key/RowId extent
for a successful complete projected BIGINT scan. The capture records a
32-lane bounded coverage mask in original schema ordinal order. Construction
and complete dense validation cover all schema lanes. A selective projected
scan covers only the demanded lanes, including its nonnullable unary primary
key. In particular a consolidated observation never proves an unrequested
tile. Keep this extent separate from the retained exact-interval payload cache.

A short bounded BIGINT range with direct projected cells can also bind its
sorted original lane ordinals and key position once and use a typed selective
scan of either row records or segment locators. The projected reader's
complete row, cell and resource debit remains the original schema width.
For inline row records the canonical compact decode checks the entire tagged
record before copying requested lanes; the ordinary owning decoder handles
alternative records and their exact errors. For an eligible segment the same
raw range-tile operator verifies demanded blocks in schema order and their
full coordinate domains. The locator's original RowId, version and segment
witness are checked before any cell is read. Each reached row returns its
checked key even upon exclusion; the other requested lanes become observable
only on selection. A short typed range scans to completion before publishing
its optional dense range extent. A failed or interrupted scan cannot publish
an observation. No unrequested segment lane is validated or represented as
covered. A typed projection does not become an ordinary materialized-row
scan witness for another consumer.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Fresh admitted nonnullable BIGINT projection, original unary primary key present and bounded signed interval | Bind the complete sorted original ordinal sequence and primary position to the same cursor. | Typed range scan state with fixed-width destination and optional extent observation. |
| Reached record or segment | Use the canonical checked projected representation. At each new segment tile admit demanded raw blocks in original schema order, then inspect the key and requested selected values. Settle the ordinary full-schema catalog debit before reporting selection. | Checked outside/selected step with original read and diagnostic order. |
| End or failure | Settle terminal locator checks on clean completion; retain only the validated projected lane mask and exact actual resources. On failure discard the private observation. | Same range values, order and first error as ordinary projected scan. |
| Later ascending unsliced ordered range | Admit row-record projection under the same narrow typed range guard as segment projection. Use the existing exact owner/lane-qualified extent before reading, or learn it from the ordinary checked typed range scan. | Native window seek for both placements, including the delta route and direct all-lane shapes below the earlier column threshold. |

For N rows, W requested lanes and M bounded matching rows, the raw segment
route verifies all reached demanded encoded blocks in their ordinary order
and reads O(N+MW) native cells instead of decoding W owning values per row.
The row-record route retains the checked canonical tag and extent validation
for each reached record, O(NC) bytes for C physical columns, and copies O(NW)
native cells with no per-row allocation on the admitted inline form. A
selected row copies only its output projection. Both retain O(W+C) bounded
scratch and the existing per-column tile frames. The optional checked extent
retains constant space and reduces subsequent matching windows to their
existing logarithmic directory seek plus output cost. Cold acquisition still
reads the complete demanded source and checks all original reached data
pages. No persistent skip authority is inferred from unvalidated metadata.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Fresh native, pure placement, eligible sorted projection including primary | Retain the checked original lane mask and primary position after projection admission. | Optional private extent; no extra data reads. |
| Successfully admitted ordinary projected row | Observe the admitted key and consecutive RowId; for a segment require its ordinary checked ordinal to equal the encounter coordinate. The ordinary row or segment decoder has checked the exact reached locator and row version. | Extend the coverage extent, or retire the observation on inversion, gap or placement mismatch. |
| Clean complete scan | Require complete live counts, same exact owner and descriptor, pure placement and no rewind. Keep the actual data-read debit and original visit/row-byte allowances. | One bounded lane-qualified observation per binding. Keep a prior superset when its recorded full-read allowances are no tighter. Rejection, interrupted scan or incomplete source observation publishes no witness. |
| Fresh cursor in same binding (including an identically prepared projection) and short bounded range | Require the complete demanded lane set to be contained in the observation, including the primary, or use the canonical all-lane construction. Admit original full-source resource and SQL bounds. | Compute the selected ordinal interval without rereading skipped lanes or locators. A coverage or resource decline follows ordinary scan. |
| Read the selected interval privately | Seek once, validate expected RowIds, reached record/segment witnesses and signed keys, and gather only the admitted lane set in a checked compact native rectangle. Construction still requires canonical current revision. An observed row version is checked against its actual immutable record or segment witness. | Same typed values and order. A private read, bound or allocation failure discards the rectangle before any work debit. |
| Downstream direct projected window, derived JOIN or all-lane ranking | Settle the original work law and output admission, including all skipped rows and ordinary sort schedule where applicable, then emit the checked cells. Reuse an all-lane consumer only when full coverage exists. | No partial publication, additional persistent metadata, retained file authority or weakened NULL/error contract. |

An observed immutable epoch can contain mixed logical row versions, because
each reached original record and each selected reread validates its own
identity and revision. A selected record may not substitute another RowId,
version or segment ordinal. Skip authority comes from the complete prior
checked observation under the identical registered epoch and lane coverage,
along with the conservative recorded full-read allowances. Physical errors
on previously admitted unchanged bytes that are no longer read have the
existing native proof-reuse interpretation. Errors on reached selected pages
fall back to the ordinary scan before SQL debit or output admission.

For N live rows, C schema lanes, W demanded lanes and M selected rows
(M <= 128 and C <= 32), adding a mask and contiguous-key check requires
constant observation storage and O(N) scalar comparisons during the ordinary
O(NW) projected decode. With a complete all-lane dense range scan, the existing
raw checked tile reader validates every carrier in schema order and decodes
only the key for excluded rows. This permits O(N + MC) native value reads
plus the original validation of reached tile bytes. Reuse requires O(C) bounded
lane-mask construction, logarithmic directory seek plus M adjacent locators,
and O(MW) typed output cells. The rectangle retains O(MW) native cells with
no per-row allocation, and the private read cap is unchanged. A validated
full row representation may still require an owning decoder when the inline
projection declines. No shape relies
on a hash collision bound or unverified ordering. A failed speculative attempt
adds at most that bounded interval before replaying the ordinary full scan.
Check partial lane capture, complete capture, fresh reopen, mutation and old
owner, mixed versions, fragmented RowIds and keys, covered subset, uncovered
column fault, tight row/page allowances, zero matches and exact SQL work. The
[native reader tests](../../../tests/paged_catalog_reader_tests.cpp) retain an
actual damaged unrequested carrier and validate the ordinary SQL rejection
when its lane is demanded, together with a real mixed-layout decline and an
independently built pure segment retaining the original mixed row versions.
They compare the ordinary and typed projection page debit and first bounded
resource errors, cross a raw tile with an excluded corrupted carrier, reject
widened coverage, exercise rewind, and verify cold and changed-interval
ordered SQL and derived JOIN results on the checked owners.
The [writer range tests](../../../tests/paged_catalog_writer_tests.cpp) check
partial and complete observations, projected subsets, incumbent limits and
pinned predecessor ownership.

The complete native range observation of inline row records admits only fixed-width inline BIGINT bytes.
It checks every tag and extent even when only the key is copied. The raw
segment range path at this width and nonnullable schema checks every reached
column block, its complete delta domain, the locator witnesses and the
segment coordinates. Thus an excluded row's unrequested payload can be
reconstructed without another semantic failure. In this fixed shape, page
requests of a fresh full range scan are independent of match membership. The
record or segment carrier requests are unchanged by projecting the selected
lanes. A row using the ordinary decoder's alternative representation declines
observation because its page trace is not covered by this argument. Exact
visit allowance from the preceding pass covers any checked tombstones outside
the consecutive live extent. The observed full-source request debit replaces
the canonical page-count estimate only for this exact same binding. Both
construction and observation retain the immutable-owner physical reread
qualification described above.

For selected payloads, a private bounded typed scratch row is filled using
the admitted inline projection or dense segment frame reader. The latter
settles the covered lane set and reuses checked tiles for subsequent rows.
An unsupported inline representation follows the ordinary row decoder.
Admission validates the exact primary coordinate before appending the complete
selected native cells to the bounded flat rectangle. Any mismatch or
read/decoder rejection discards the private attempt and keeps the ordinary
cursor unadvanced.

For `N` live rows, `C` columns and `K` matching keys with `K <= 128`,
the writer observes an additional `O(N)` scalar sequence with constant
state and the same canonical source passes. The admitted statement keeps
`O(KC)` private selected cells, `O(HB)` directory scratch for a path of at
most `H = 33` nodes of `B` page bytes, and the same bounded payload reader
scratch. The seek and contiguous scan visit `O(H + L)` directory pages,
where `L <= K` is the number of reached leaves on success. A contiguous
subtree of a tree with at least two children per branch has fewer interior
branches than leaves, plus at most two partial boundary paths. Each reached
page is checked once and holds a bounded number of entries. With `B` treated
as a dimension, directory byte checks take `O(B(H + L))` work; each checked
page and locator also incurs the bounded path and reserve-membership checks
of the ordinary cursor. For the fixed page format this is lookup path plus
output. Record or segment lane checks remain complete, with dense tile reuse
and at most `O(C)` scalar scratch beyond the `K` owning result rows. The
observing scan adds `O(N)` scalar work and constant private state to the
ordinary full-source traversal. The reader retains `O(1)` witness metadata per
entry. No SQL work charge is saved. The bounds include the directory's
full-source visits, dense inline row bytes or segment group/tile requests;
the attempted direct read has its own shared page cap of at most 65,536
requests and an independent `K`-entry visit cap. A failed attempt can reach
one more leaf before detecting exhausted visits and pays at most this bounded
speculative cost before ordinary traversal. An empty
intersection performs no selected data read and still settles every
ordinary predicate debit. Exact work/result admission remains the same in
all cases, including empty and signed endpoint extremes.

Selectivity admission avoids speculative setup when a short source can be
read more cheaply by the sequential cursor. It is a
cost decision after exact intersection, independent of geometry and
diagnostic admission, and uses division to avoid overflowing the bound.
The earlier 1,000-row, three-column first JOIN with 16 selected keys
showed increased latency from repeated directory-page traversal. The
single-seek strategy removes those repeated descents. Its qualified cost
admission requires at least 256 source rows and at least four source rows
per selected key. Five paired first-live-window controls at 256 rows with
64 selected keys, three and 30 columns and both layouts measured paired
median ratios from 0.915 to 1.048. At 512 rows with 128 selected keys,
including a crossed segment tile, ratios ranged from 0.778 to 0.916. The
additional native scale controls cover larger sources and ordinary
fallbacks. A disjoint interval continues to require no selected data read.
[Paired native observations](../../../engineering/evidence/native-v3-contiguous-read-2026-12-19/README.md).

An ordinary scalar TEXT range or bound direct TEXT comparison/pattern
predicate can use the same checked inline TEXT shape as negative primary
lookup. Prepare the range or predicate from the ordinary bound residual.
On a complete admitted nonnullable inline row, the cursor settles all row,
cell and byte charges before lending the selected TEXT for the synchronous
matcher. The range uses its existing pure binary comparison and inclusive
or exclusive endpoints. Equality, inequality and bound LIKE/SIMILAR use
the same text matcher as the owning residual, with the original root and
leaf debit, constant pattern preparation, decoded subject validation and
ordered comparison/matching debit. A matcher failure returns the same
diagnostic after the ordinary materialization attempt on that row, which
preserves the earlier owning row allocation failure if one occurs. A declined
view uses the full decoder first. A successful exclusion needs no owning
row; a selected row uses the same typed decoder and transfers the original
owned values without a second catalog debit.

Each successful step reports the length and either one owning selected row
or an exclusion. For the range the executor debits the original seven units
and combined two length charges before appending or making another read.
For a direct comparison or pattern predicate the debit is consumed by its
ordinary bound matcher after reader admission and before the next row.
The same matcher state and charge apply to the owning residual. Nullable
and other declined schemas retain the ordinary SQL NULL and fallback laws.
The current sort,
slice, DISTINCT staging and early stop consume only the admitted rows. An
error rejects the scan before visiting any later record. Grouping and
ranking scans retain the ordinary ordinal-bearing path. All original page
requests and fallback diagnostics remain in order. With R rows, C columns,
L bytes examined by TEXT comparisons and M selected rows, the inline
strategy requires O(RC + L) validation and matching work for direct binary
comparisons, with L accounting for visited comparison bytes, plus O(MC)
cell materialization and the checked matching payload bytes. Pattern matching
retains its existing bounded per-subject validation, pattern and comparison
costs including long/invalid input and the first SQL failure. Additional
strategy state is constant and does not retain record views between steps.
Actual allocation failure remains possible on paths that allocate.

### Fused native row filter and direct projection

An ordinary ungrouped, unranked, non-DISTINCT scalar statement can use
the existing checked dense BIGINT row source when a bound local BIGINT
predicate and every projection are direct ordinals. Admit a schema of
nonnullable BIGINT columns within the inline width, an output width
within that same fixed bound and a source large enough to reach the
ordinary row block threshold. An already projected segment input, admitted
direct indexed point/window, expression projection or unsupported source
retains its existing strategy. The signed predicate selects its ordinary
comparison law once, including known-NULL or presence outcomes.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Admitted next row | Use the complete checked dense row reader; borrow the checked inline stream or the same decoded native scratch. Settle the original source row, cell, page and byte allowances. | One reached native row or ordinary first storage failure. |
| Reached checked row | Consume the exact predicate debit and read the selected predicate lane. Exclude a nonmatch without constructing an owning row or decoding its unused inline lanes. | Same selection and logical work as the owning evaluator. |
| Match | In the streaming route settle OFFSET first. Admit the original output row/cell limits; its fixed nonnull width proves the byte limit before consuming the complete direct projection debit. Gather only the original projected ordinals into bounded native scratch and transfer through the existing `SelectRows` stage. | Same encounter sequence, duplicate projection lanes, owning output, spool failure or work rejection. Stop at the same reached FETCH boundary. |

No later source row is read before the current predicate, projection and
result-stage outcomes are settled. The typed carrier has no unchecked
signed payload patterns and does not permit omitting a reached malformed
tag or row-byte constraint. Its ordinary decoder controls declined
carriers. The fused operator still uses the original result storage,
sorting and slicing routes and publishes a completed page reader. For R
reached rows, C source columns, M matches and W output columns, work is
O(RC + MW), including all tag checks, with only bounded native scratch
of at most two inline-width arrays. Retained output and spill bounds are
unchanged. This is the row-ordered pipeline of the shared typed operators;
multi-row vector admission requires a separate complete prefix/failure
proof before reading ahead.

### Completed short TEXT primary-order observation

A native immutable table with a unary nonnullable TEXT primary key and
no segment manifest may retain a complete encounter-order witness in its
exact checked binding. This includes a logically consolidated table still
owning only row records. Its descriptor's consolidated count alone does
not determine physical placement. Ordinary locator admission rejects every
segment locator without a manifest, and end-of-directory admission verifies
that the consolidated count fits the observed live extent. The ordinary
negative-primary verification or
an admitted blocking direct ascending TEXT range scan already traverses
the complete source. On this traversal, observe each admitted primary
key of fewer than 64 bytes, the first live RowId, and the number of
reached rows. Require strictly increasing binary TEXT order and adjacent
live RowIds. A duplicate, inversion, long key or gap declines the witness.
Row versions can differ because each reached record is checked against
its own locator. A complete traversal covers every row, including all
unprojected fields and byte/row/page admissions. Retain two bounded key
copies (first and last), exact live count, first identity and the reached
read and row allowances, only after the final locator checks succeed.
No observation performs a source read of its own.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Fresh native binding and qualifying full-source traversal | Observe checked key bytes and RowId only after the original row admission, retaining no view into a record page. | Provisional witness, or retire the observation on the first declined key or identity. |
| Complete successful traversal under the registered epoch | Require all reached rows and physical budgets, and the original end-of-directory checks. | One fixed witness for this exact weak epoch and binding. Failure, rewind, partial traversal or changed ownership cannot publish a witness. |
| A later blocked scalar direct ascending range on the same primary column | Check the binding's exact owner, absent segment manifest, proved live count covering the descriptor's consolidated extent, full-source page, visit and row-byte allowances, keys and endpoints under the short-key bound. Attempt boundary resolution under an independent bounded private read allowance. Known first/last keys certify exterior bounds. An exact checked primary index hit certifies an interior endpoint only after confirming the actual source record's key and identity. An absent interior endpoint uses binary search over the witnessed dense live RowIds. | Exact lower and upper encounter coordinates, or decline the private attempt into the unchanged ordinary cursor. |
| Selected interval fits the bounded candidate cap and selectivity | Seek the first RowId once using the existing checked directory cursor and read each consecutive requested complete record. Check identity, key inclusion, strict order and a separate bounded candidate byte allowance. | Owned candidates in original encounter order, with no change to the ordinary cursor or SQL work. |
| Complete candidate and original SQL admission | Use the direct window plan to admit the complete original predicate, projection and native ascending sort work and row/cell limits. Verify projected byte charges over every candidate, including skipped output. Because all primary keys are short, both TEXT comparison length surcharges are zero. Transfer only the original window of the bound direct projections. | Exact sorted owning or paged result. The ordinary comparator schedule and full-source predicate work still govern logical acceptance. |
| Decline, speculative read or admission failure | Release private candidates and execute the ordinary scan with its unchanged cursor and SQL budget. | Original first reached source, predicate, result or sort failure. A partial candidate never escapes. |

The witness belongs to the exact lane binding, including the registered
epoch and table descriptor. Overwritten bindings and changed generations
cannot lend it to a new snapshot. A native reopened owner must first
perform its own complete traversal. Pinned old owners may reuse only
their own matching witnesses. Current row checks continue to use the exact
qualified page reference, record version and complete declared schema.
The reference primary lookup suggests an endpoint. Its absence or
an independently malformed index cannot cause an ordinary range to reject
at a new diagnostic point. A reached speculative error declines the
private attempt. Successful byte and work pre-admission proves no logical
failure can occur in an omitted predicate, projection or comparison.
Repeated physical transfers of bytes already observed under the exact
immutable owner may disappear, as for the other completed-read witnesses.

For N live rows and directory height H, witness preparation adds O(NK)
short-key comparisons and copies on the existing ordinary scan, where
K < 64 bounds key bytes, plus constant retained state. An interior exact
index hit requires one index traversal and a source record check. The
general boundary resolver uses at most O(log(N+1)) checked directory
lookups per endpoint, each O(H) page visits. Following the first seek,
the interval visits only its M consecutive admitted records, with
M <= 128 and a fixed candidate byte cap. Total speculative page reads
and visited candidate coordinates are bounded independently of ordinary
allowances. The extra cost of a declined attempt is at most that bounded
prefix before the ordinary complete scan. There is no retained row or
key vector proportional to N, and no new persistent index or owner.

Verify exact and absent endpoint bounds, reflected predicates, empty and
exclusive intervals, offsets and fetch, owning and paginated output,
work-limit rejection, wide values and unsorted or fragmented identities.
Check stale witness rejection after update and erasure, mixed record
versions, pinned old epochs, a reopened file and tighter read limits.

The cache is serialized with the file under its commit mutex. It keeps
at most four sets of values and projection ordinals, with at most 64 KiB
of BIGINTs and 256 projection ordinals per entry. It does not pin roots
or borrow row or parameter memory. A hit takes the common binding cost
plus O(C + RC) time and O(RC) independent output space for C projection
columns and R returned rows. The hit reads only checked metadata and
avoids input data and private sort I/O. A miss adds a fixed number of
O(C) comparisons and at most one O(RC) retention copy to ordinary work.
Cache churn or unsupported queries retain the ordinary worst case.

Verify equivalent offset, fetch, direction and signed bounds on
delta and consolidated owners. Check crossed cache keys, narrow
queries over unsorted encounter order, repeated owning and paginated
outputs, retained predecessors, updated rows, and checked corruption
outside the requested interval on an uncached read.

## Aggregate replay

The scalar COUNT star path retains up to four completed cardinalities
under the file commit mutex. Each entry is constant size and does not
pin its root. Retention and reuse require the exact registered native
epoch's object and control block, the qualified table, and a fresh cursor.
Record the remaining page allowance after binding and the visit allowance
at the successful count's admission. A future count admits at least those
allowances before reuse. These conservative bounds also cover a count
whose actual directory had fewer visits or pages. A callback source,
rewound cursor or insufficient allowance uses the ordinary checked count.
The binder and cursor still check the actual table and
schema; a miss visits the entire directory under the ordinary locator,
page, row and cell guards unless the [terminal constructed count](v3-paged-table-read.md)
admits the same directory and manifest witnesses through the exact native
construction. That proof is used only when the evaluator demands no
source cells and the final parameter count already agrees. The complete
construction or checked traversal establishes the count. The issuance
counter is insufficient. An empty table
is a valid completed count. An unsuccessful traversal, final parameter
check or result staging cannot fill an entry. Zero FETCH does not demand
the directory or produce an entry.

A terminal scalar COUNT star has no demanded source lane. After the ordinary
SQL binding identifies that exact shape, it does not prepare a projected
row decoder, including an empty projection. The checked directory count
and the constructed count therefore start with the same fresh cursor and
the existing aggregate evaluator and result admission. Other aggregate
and row consumers retain their original projection preparation.

On reuse the ordinary aggregate applies the current OFFSET, FETCH,
projection label and statement work to the retained count. Directory
visits are independent of SQL expression work. Same-owner immutable
pages and the exact retained epoch bound the proof as for completed
primary-key windows. A hit adds a bounded set of constant-size key
comparisons to common binding, without directory I/O. A miss adds
constant time and space to the ordinary live-locator traversal.
Verify zero, nonzero, changed and pinned predecessor counts, freshly
owned paged output, and a damaged uncached directory.

### Completed filtered BIGINT SUM

Under the owning file's commit mutex, up to four constant-size group
witnesses can be retained for the direct filtered SUM shape in the state
table. Admission requires the checked projected BIGINT source with row
records, a sole direct SUM expression and a bound filter on the same
original nonnullable column. DISTINCT, HAVING, ordering, ranking,
grouping keys and result windows use ordinary execution. Preparation and
exact parameter-count validation precede lookup. The file owner and
exact retained epoch establish immutable source identity. Admission
requires the native cursor's registered epoch owner as established by
the file registry. Lookup must match the epoch object and its control
block through the retained weak reference. The key also
includes the catalog and table identities, original column ordinal and
normalized predicate with its bound signed operand.

A witness starts absent. Its miss records the checked group cardinality
and exact WHERE work from the ordinary complete membership pass. For a
nonempty group, the checked SUM replay or terminal fold establishes the
signed integer and its exact fold work, preserving each intermediate
overflow check in encounter order. An empty group retains the zero cardinality
and evaluates SUM as NULL through the ordinary evaluator. Advance to
completed only after successful result staging and final parameter
validation. A traversal, scratch, arithmetic, work or staging failure,
including an overflow which the final mathematical sum would cancel,
leaves this witness absent. Round-robin replacement bounds retained space
and does not pin roots.

For a completed witness, consume the validated WHERE work at the ordinary
membership boundary. Seed the statement-local direct SUM fold result only
for a nonempty group. Its ordinary reuse path consumes the full original
fold work; the ordinary projection and output admission still execute.
Thus lookup preserves the logical work, ordered arithmetic prefix and
final result ownership. An unvalidated owner or epoch, different bound
filter or unsupported shape requires the ordinary checked traversals.
Lookup examines at most four keys and retains O(1) space. A hit incurs
common binding, constant group work and output staging, eliminating the
two N-row traversals and membership scratch I/O. A miss adds constant
cache lookup time and space to the terminal fold or replay below. The measured
reuse opportunity depends on repeated admitted calls in the same epoch.
Verify changed bound comparisons, predecessor snapshots, empty and
nonempty groups, overflow prefixes, parameter mismatches, output labels
and result ownership against the ordinary execution route.

### Proven terminal fold on the first scan

For the same registered native source and direct SUM guard, additionally
require that preparation selects one compact nonnullable BIGINT lane.
Bind the nonnullable signed comparison (including constant NULL and
presence outcomes) before the traversal. On each successful unary projected
read, consume the original predicate debit and test the native signed cell.
Only a selected cell invokes the common membership admission and mark.
The ordinary full row reader, bound Value comparator and membership
operator remain the reference for unadmitted shapes. During the complete
checked WHERE and membership traversal, accumulate
a private signed subtotal in encounter order. Use the same signed
addition bounds as the ordinary evaluator. Any rejected prefix abandons
the speculative subtotal and preserves the ordinary scan, membership
transfer and replay. No arithmetic failure is exposed by speculation.
Source, WHERE work, row limits and existing membership write failures
retain their original precedence.

The typed scan does not box the successful unary cell or construct an
expression context per reached row. The original signed comparison laws
and NULL predicate behavior hold, and each row settles the same WHERE
debit before its membership action. Membership and ordered checked
arithmetic remain identical; any failed terminal proof replays the
ordinary projected rows in original order. This adds constant native
scratch and preserves the ordinary O(R) row traversal, O(RC) inline tag
validation and bounded membership storage. Neither the typed read nor a
constant false predicate omits a reached page or row admission.

A complete, successful pass establishes every row and projected lane
that the ordinary replay will reach. The immutable registered native
epoch is still held by the same file owner. Before taking a terminal
fold, conservatively prove that replay would fit its remaining source
page allowance. The first-pass total page use bounds the fresh directory
and row-record request counts. The directory repeats the same prefix.
The single retained row-record page can save initial misses, and overflow
pages take the same checked route. Segment requests require a separate
bound because nested cached frames can change the request sequence.
Every reached segment ordinal is in its increasing consolidated prefix.
For one projected lane, a tile can require at most one witness and one
column-block request, each with at most the segment directory depth in
additional requests. Bound all such segment reads, independent of the
retained frames, plus the manifest. Add this bound conservatively to
first-pass use. If their sum exceeds the remaining allowance, use the
ordinary replay. A completed cursor and fresh per-traversal row, cell
and byte counters ensure the original replay prefix meets those limits.
The proof applies only to the terminal sole projection in which subsequent
SQL evaluation cannot consume any replay page allowance.

At the ordinary direct SUM fold boundary, require sufficient logical
work for all members. Debit precisely two steps per selected member.
Check the private membership words in increasing order through the last
selected ordinal, through the same scratch reader that ordinary replay
uses. Since the private membership writes already succeeded, their
checked read values establish the same member sequence. Check its
cardinality. With the arithmetic prefixes and replay allowance already
proved, no new deterministic source, work or arithmetic failure can
compete with a membership read failure. The first reached scratch error
therefore retains precedence. The verified subtotal can seed the
statement-local direct SUM value. Complete the ordinary expression,
projection, result staging and final parameter checks as usual.

The read proof relies on the native immutable page contract and excludes
callback readers. A shortfall in the bound, an overflowing prefix or an
unsupported binding leaves the original checked replay responsible for
the outcome. The speculative subtotal and page proof cost O(1) space.
The accepted first call traverses N live rows once and at most ceil(N/64)
membership words in order; an ordinary fallback retains both row passes,
with at most one additional checked addition per matched row. Membership
storage and its independent scratch I/O remain bounded by the ordinary
contract. Measure first calls separately from completed witness hits,
including delta, consolidated, mixed, sparse, no-match, short and
overflow controls.

For N live rows, WHERE membership occupies at most ceil(N/64) words.
The initial scan ranges over all reached locators. A global scalar
aggregate retains a bounded row view and, when needed, one owning running
extremum or subtotal per active expression invocation. The statement
can also retain one fixed-size successful BIGINT SUM result and its work
charge per bound source column. An uncached aggregate replay visits each
selected ordinal in encounter order.
Total work accounts for all executed expression visits, page requests,
directory steps and decoded bytes across the initial scan and replays.
All page requests share the same decreasing allowance. Each replay has
the same bounded stack and row scratch as the original scan. Grouped keys,
keyed ranking and derived relations with shared or competing consumers
need separate execution contracts.

Verify ordered aliases, signed keys, NULLs, repeated keys, DISTINCT,
OFFSET, FETCH and zero FETCH. Verify errors in rows outside an ordered
window. Compare COUNT nullability, SUM arithmetic and MIN/MAX typed
ordering with the ordinary result. Verify keyless ranking across a
filter, an ordered result and an aggregate group. Verify WHERE error
precedence over aggregate arithmetic and a reached page failure without
a result prefix. A restart witness checks the exact page allowance and
the terminal outcome after an exhausted replay.

The `paged_filtered_sum` native test verifies 75,000-row dense and sparse
membership spills in delta, consolidated and mixed layouts. Its separate
CTest invocation keeps the ordinary paged execution suite and the spill
fixture within independently bounded native race checks.

The [typed selective range qualification](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/join-pipeline-results.md)
records 180 exact observations and independent replay of 84 summary rows.
For a 100,000-row six-column source returning 32 directly projected ordered
rows, the delta warm median changes from 6.218167 ms to 20.625 µs, a paired
ratio of 0.00332787. The reference median is 16.292 µs. The consolidated
warm median is 44.708 µs. At 1,000 and 10,000 rows, delta warm paired ratios
are 0.253046 and 0.0301134 respectively. Cold acquisition still validates
the complete demanded source. At 100,000 rows its medians are 7.311083 ms
delta and 9.076792 ms consolidated against 51.542 µs reference, with a
consolidated paired ratio of 0.844733. The 1,000-row delta cold paired
ratio is 1.20956. The compact typed projection path requires the bounded
128-key interval and original schema width of at most 32. Unsupported
projections or wider intervals retain their existing ordinary path.

## Unary record SUM replay

For a prepared projection containing exactly one nonnullable BIGINT lane
and zero consolidated rows, the source's scalar and projected-row
overloads enter the same record decoder with the same admitted lane.
The scalar consumes the only decoded integer directly. A wider record
still takes the ordinary checked decoder. An unfiltered aggregate retains
the original directory count and attributes the empty result to the ordinary
group rules. A filtered group still visits rejected ordinals, reads the
membership word after its corresponding source row and stops after the
last accepted value. Reuse an existing checked total first when eligible.

Require the compact column ordinal zero and an exact direct BIGINT fold.
Keep ordinary row materialization for nullable lanes, mixed layouts and
multi-column projections. Each selected member consumes its original two
work units, then adds once to the preceding signed prefix. Do not combine
blocks or reorder operands. An overflowing prefix still fails even if a
later value would cancel the excess. Preserve the same cursor rewind, row,
page, work, snapshot and cooperative handoff schedule. Release every private
owner on rejection and install only a complete checked fold.
For R replay visits and M matches this retains O(R + M) row and membership
operations in addition to the identical checked page I/O, O(1) fold state
and the ordinary independent membership storage. Remove the single-cell
row wrapper and value transport on each compact row. Check against an
equivalent expression SUM with a distinct physical projection, including
an unfiltered companion COUNT, sparse selections, no members and overflow.
