# V3 paged statement results

This model refines [private SQL row storage](v3-private-sql-rows.md) and
[SELECT ordering](select-ordering.md). Row payloads and encounter coordinates
have separate owners. A statement may retain small payloads in memory.
When the admitted resident allowance is exhausted, a private paged owner
holds the exact projected rows. The caller-visible result includes only
the rows accepted by the statement and its window.

| State | Guard and action | Outcome |
| --- | --- | --- |
| Bind | Check projections, key ordinals, expressions and window arguments in ordinary order | Candidate collection or a checked SQL rejection |
| Collect | Evaluate each projected candidate and its ordinary row, byte and work charges | Complete private projection; evaluate DISTINCT before accepting the next candidate |
| Promote | The resident byte or row allowance is exhausted on an admitted blocking SELECT | Store each accepted row in encounter order and replace its resident payload with a stable frame coordinate |
| Page frame coordinates | The bounded compact key cache does not represent every projected row and the native sort schedule is qualified. Transfer existing frame offsets in encounter order and append later offsets to checked private pages. | Stable ordinals with a fixed resident prefix and checked page windows. |
| Compare | Resolve one candidate and one accepted row, or two accepted rows, from the current owner | Borrow two independent views for the ordinary typed key comparison, with the same debit and NULL rule |
| Sort paged ordinals | Initialize a checked mutable ordinal range with the same encounter order and apply the qualified ordinary comparison schedule. Each move and swap changes only the private ordinal permutation. | The checked output window uses the original tied-key order and comparison charges. |
| Page compact BIGINT candidates | The qualified compact strategy reads a durable relational source. For a known large unfiltered range, open checked record pages before collecting. A filtered range retains at most 16,384 matches before promoting its prefix in encounter order. | The complete private sequence retains each normalized key pair and its source ordinal. |
| Sort compact BIGINT records | Borrow the same comparison-driven sort through a mutable range of the original record value type. Compare the first signed key and charge the second comparison only for tied first keys of a two-key sort. | Equal keys remain equivalent and the admitted comparison and work sequence matches the resident compact route. |
| Compact BIGINT completion | The qualified compact ordering strategy has settled its sort and final window | Gather the retained coordinates in the same order. A paged destination receives each admitted row before gathering the next. |
| Finish | The membership index is closed and the ordinary sort/slice phase has selected its window | Deliver the final rows in window order to the owning or paged consumer |
| Error or close | A check or private transfer fails, or the statement owner is released | Release the private buffers and scratch descriptors |

Compact completion preserves the comparison schedule and logical debit.
The output transfer begins after those checks settle. The paged
destination owns any partially transferred rows until statement
completion, including on a later checked scratch failure.

The compact record is three signed 64-bit cells encoding two comparison
keys and a checked nonnegative source ordinal. A descending BIGINT uses
the signed bitwise complement, including at the endpoints. Admission
already excludes NULL sort keys. A record occupies integral slots in one
checked private cell page. The sort copies and swaps whole records so key
reads stay with the moved coordinates. Only the exact retained window can
request source values for projection. An out-of-range ordinal rejects.
If collecting a candidate encounters a failed private transfer, finish the
ordinary source traversal without further writes and settle the failure
before comparison or output. A later source error during collection takes
precedence over that deferred transfer failure. During sorting a reached
private read or write failure discards the candidate and result together.
An ordered range emitting directly to a page destination skips allocating
an owning result vector for the same window.

For `N` visited rows, `M` accepted compact keys and `W` retained rows,
collection reads `O(N)` fixed-width candidates and writes `O(M)` scratch
cells. Promotion copies its bounded prefix once. Sorting performs
`O(M log(1 + M))` comparisons, with at most two key comparisons per callback
and bounded page reads or writes per record operation, including skew and
the reviewed heap fallback. A paged sort retains fixed page windows and
bounded sort recursion, with `O(M)` private disk extent and `O(W)` final
row projections. The filtered prefix and its private pages can coexist
until promotion settles. Resident, small and unsupported shapes preserve
their existing admission and work contracts. Verify page cuts, equal keys,
signed endpoints, one and two keys, filter selectivity, an empty window,
exact work exhaustion and a failure before publication.

Only fields selected by ORDER BY are compared. A bounded compact cache can
retain these fields while the payload is paged. If a TEXT key or many key
cells exhaust that allowance, comparisons resolve the same values through
private pages. The qualified comparison-driven sort receives the same
comparator decisions and initial encounter order, including equivalent keys.
DISTINCT shares the same ordinal namespace across promotion of its frame
owner and ordered membership topology. An accepted
candidate retains its ordinal even when its byte representation changes.
Logical row, cell and work limits apply before publication. Cache hits change
physical I/O only. Scratch I/O, allocation and checked frame failures are
private physical failures.

For N candidates, B bytes of accepted rows, K compared fields and O
returned bytes, the private extent is O(B), with each accepted payload
written once. Ordinal metadata is O(N), restricted by the existing query
row cap. The retained payload is bounded by the resident and comparison
allowances and at most a constant number of checked row frames. On a
cache miss a comparison reads at most two frames. Sorting still performs
O(N log N) comparisons and membership uses a bounded balanced tree with
O(log N) comparisons per candidate. Include TEXT bytes compared, admitted
physical reads and output bytes independently. The final owning API must
allocate O(O) output, while a paged consumer can read one bounded batch.

## Owning cursor identity projection

The scalar named-source cursor already owns the complete checked row in its
declared column order. A bound direct projection of every source column
exactly once in that order can transfer the row's owner to the ordinary
result collector, including a blocking ORDER BY. Require the ordinary
unprojected cursor, no WHERE, DISTINCT, grouping, aggregate, ranking or
active correlation. Projection labels remain those of the ordinary binder.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Visit checked source row | Advance the same owning cursor. For streaming OFFSET, discard the reached row before projection and decrement OFFSET. | Identical source visits and early stop. |
| Admit candidate | Apply the ordinary result row and cell guard. Visit each cell in column order, settle its one projection work unit, then apply the ordinary typed payload-byte admission. | Same accepted extent and first logical failure, including when a byte guard competes with a later work charge. |
| Transfer | Move the complete admitted row into the existing result collector, advancing the same streaming FETCH and byte counters. | The original typed values and ownership, including binary TEXT, with no second projected cell allocation or copy. |
| Finish or reject | Use the same candidate promotion, sort, OFFSET/FETCH window, page destination and final parameter-count check. | The ordinary result order or private rejection without a published prefix. |

No cell is retained from the source cursor after its row moves, and no
later cursor operation can invalidate the collector's owned payload.
There is no correlated ownership debit on the admitted shape. For N
visited rows, P columns and B selected payload bytes, accounting remains
O(NP) in the worst case and the source must decode its checked bytes.
The transfer adds constant ownership work per admitted row, avoiding an
additional O(B + NP) projected payload copy. Resident, compact and
ordinary paged ordering owners keep their original bounds and comparisons;
emitted rows or page delivery still require their existing owning values.
Declined shapes use the ordinary projector with no speculative traversal.

### Complete owning ordered TEXT result

For a complete identity projection containing at least one TEXT column,
the owning scalar query API requires every admitted output row. Admit a
blocking ORDER BY without an OFFSET or FETCH, WHERE, DISTINCT, grouping,
aggregate, ranking or active correlation on the qualified native
comparison implementation. The caller requests the ordinary owning
`QueryResult` and has no page destination. Every candidate must become
part of that result if the statement succeeds.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Bound complete owning result | Select the ordinary result vector as the single payload owner before visiting any source row. | The ordinary checked cursor and private result owner start empty. |
| Each checked source row | Apply the same row/cell admission, per-cell work and byte checks, then move the complete row into the final result's private vector. | No separate scratch encoding or retained sort-key copy is needed. The same candidate extent and encounter order are present. |
| Complete source | Invoke the existing `Row` sort and typed comparator with the original sort keys and work budget. | The qualified schedule of ordinary boxed rows, including equivalent keys, comparison debit and first work rejection. |
| Rejection or completion | Retire the private vector on failure, or return it as the ordinary result. The final parameter-count check is unchanged. | Exact owning result or existing first logical error. |

For N rows, P projected columns and B payload bytes, source decoding
and candidate admission remain O(NP + B) work. Sorting moves owning
row vectors and reads the same keys, retaining the native comparison
bound and the ordinary sort stack. No payload bytes move during a Row
vector transfer. The sole retained payload is the output's own storage,
bounded by the existing row/cell/byte caps and geometric vector growth,
with at most the ordinary currently reached cursor row. A rejected
statement can temporarily retain its admitted prefix within those same
caps. The strategy eliminates O(B + NP) private encode/decode and
scratch transfer work for promoted payloads and eliminates copied sort
keys. All source and reached logical diagnostic checks remain in order.

Paged result requests, clipped windows, other projections and fixed-width
compact ordering retain their existing private staging choices. No result
page ownership or storage format changes. Verify large binary TEXT,
equivalent and NULL sort keys, multiple admitted keys, owning/paged order
equivalence, early result extent and comparison-work rejection, and
unqualified-library fallback. Qualify end-to-end latency and peak RSS on
the complete owning output rather than a scratch-only kernel.

For the same complete identity projection with a nonnullable BIGINT
schema, an admitted canonical inline width and a checked row identity
high water of at least one delta block (64), the cursor can instead
decode each complete checked row into one bounded signed scratch span.
Use the existing dense row decoder, including its ordinary complete
decode when the reached record declines the inline carrier. Preserve
source visitation, locator and segment witnesses, row/cell/byte
admissions and the cursor's first error. After each reached row, apply
the streaming OFFSET guard and the original result row and cell guard.
Since each admitted BIGINT result cell costs nine bytes and the
one-million-cell limit is below the result byte ceiling, no intervening
cell-byte rejection can compete with the projection work charge. Debit
the complete row width, then append the signed row to the result owner.
The blocking compact BIGINT collector copies the native lanes directly
into its existing initialized prefix. Other collectors construct one
owning Row from the admitted span and follow their original staging
and transfer path.

The span is borrowed only within the synchronous append. Its cells are
fully copied or boxed before the cursor advances. A skipped row keeps
the complete source checks and incurs no projection debit or result
allocation. For N reached rows, P columns and O delivered rows, dense
source decoding and result accounting remain O(NP). A streaming or
ordinary paged collector needs one owning row per admitted result;
compact blocking collection needs only its existing fixed-width cells
until output, constructing O(OP) result values after ordering. The
additional native scratch is bounded by the maximum canonical inline
BIGINT width and independent of N, output extent and fragmentation.
Empty, nullable, mixed-width, projected subsets, predicates, DISTINCT,
grouping and ranking retain the ordinary source/projector selection. The
same result labels, sort comparison schedule, streaming and blocking
window limits, output ownership and final parameter-count check apply.

## Bounded resident fixed-width ordering

The private payload and comparison allowances may share a single compact
representation for a durable scalar ordered SELECT. A direct, non-null BIGINT
projection owns its exact signed value in an encounter-ordered rectangular
array. An independent array of 32-bit ordinals represents the permutation.
The [ordinary ordering comparison](select-ordering.md) remains the logical
operator. Each reached key charges one work unit, compares the complete signed
domain, and reverses the sign for descending order. NULL placement has no effect
in the admitted domain. Equal tuples remain equivalent.

| State | Guard and action | Outcome |
| --- | --- | --- |
| Bind | The ordinary binder completes. The source is an unfiltered scalar cursor, with no grouping, ranking, DISTINCT or streaming. There is at least one ordering key, and every projected column is a direct non-null BIGINT. The high-water row identity exceeds the existing resident row prefix. The native comparison schedule is qualified. | Check the complete candidate cap before collecting any row. |
| Admit or decline | Let `P` be the projected width, `H` the bound table's row identity high water, and `C = min(H, query row cap, query cell cap / P)`. Check the combined allocation of `C × P` signed cells and `C` ordinals against the existing 2 MiB payload and 2 MiB key allowances. Acquire both exact-sized private owners. | Either the compact private owner is ready, or the ordinary resident/paged route runs with its original work budget and cursor position. Allocation refusal also declines before traversal. |
| Collect | Run the ordinary checked source and projector in encounter order, with candidate row/cell limits and per-cell work/byte accounting applied before append. Copy each admitted row into its next compact slice. | The initialized prefix is the complete projected candidate sequence. A source, evaluation or admission failure releases the private owner. |
| Order | Apply the same window calculation. An exhausted OFFSET skips sorting. Otherwise initialize the permutation to encounter ordinals and use the qualified non-arithmetic row-ordinal sort carrier with the same first-difference comparator. | Only initialized ordinals move. Comparison results, tuple order including ties, work charges and the first rejected charge follow the qualified ordinary schedule. |
| Deliver or reject | After comparison and slice have settled, gather each selected ordinal's exact projected values. | The owning API materializes the final rows. The paged API appends one row at a time to its existing private result owner. On failure release both private owners and publish no result. |

Admission checks the byte limit using division before multiplication. The
candidate cap fits the ordinal domain. The bound directory cursor checks
strictly increasing nonzero row identities at or below its descriptor's
high water before every locator reaches the row decoder. Therefore even a
fragmented or corrupted directory cannot produce more than `H` admitted
rows; it rejects at the ordinary source boundary before that could occur.
This upper bound adds no preliminary scan or assumption about live density.
The exact arrays are allocated for overwrite. Collection and permutation
initialization touch only the admitted live prefix, including after deletion
has made the table sparse. Only initialized cells and permutation slots are
subsequently read.
The two compact owners replace both
ordinary resident allowances and never coexist with their payload or key cache.
A paged output still owns its independent bounded prefix and checked scratch
pages. The final owning API must additionally own the emitted rows. Unsupported
input, including nullable columns, expressions, wider projections and the
unqualified library, preserves the existing private paged fallback. The compact
owner is local to the statement and retains no cached source values or cursor.

For `N` visited rows, `P` projected cells, `K` reached keys per comparison
and `O` delivered rows, the input lower bound is the checked source scan and
the output lower bound is `O × P` values. Collection requires `O(N × P)`
fixed-width copy and accounting steps after decoding. Sorting retains the
observable comparison-driven `O(N log(1 + N) × K)` worst-case work bound,
including the qualified heap fallback and adversarial equal keys. Gathering
requires `O(O × P)` construction. The combined reservation is bounded by
4 MiB, independent of the catalog extent, the emitted extent and fragmentation,
plus bounded sort stack and one projected row. The compact route performs no
intermediate payload or permutation scratch I/O. Source and paged output
transfers retain their separate bounds. A declined attempt reads no rows and
acquires at most the two bounded reservations, which it releases before fallback.
The bounded allocation trades a resident prefix for eliminating random frame
I/O within this domain, so peak RSS and end-to-end latency need paired native
observations. Verify exact ties and secondary keys, signed extrema, explicit
NULL options, full and exhausted windows, source layout transitions, work
rejection, and both completion interfaces.

### Reuse for completed relational inputs

The same bounded compact payload operator can consume a completed paged
relational row stage from the ordinary binder and matcher. Require an
ordinary ungrouped, unranked, unfiltered blocking SELECT with explicit sort
keys, no DISTINCT or existence-only projection and only direct projected
non-null BIGINT source columns. The exact completed input row count replaces
the cursor high-water upper bound. The count must exceed the existing
resident-prefix limit, and the same `C = min(input count, query row cap,
query cell cap / P)` and combined 4 MiB allowance govern the candidate.
Use the unchanged compact allocation, initialized-prefix collection,
qualified non-arithmetic row carrier, comparator and window delivery.
Only the existing ordinary row projector appends admitted rows, preserving
its logical work and row/cell limits. An ordinary failure before sorting or
an exhausted output window retains its existing priority. A declined
allocation or incomplete descriptor leaves the ordinary materialization and
paged sort path untouched. The completed relational input owners outlive the
new payload through the statement and are not borrowed by the result.

The input staging and matching costs remain independent of this refinement.
After a completed input of `N` rows with `P` projected lanes, representation
and sorting bounds are the same as the existing compact scalar strategy.
The alternative uses the same separate bounded result-sort allowance and
cannot coexist with its ordinary payload and compact-key caches. It does not
spend the shared right-key or row leases. Check full and sliced results,
including ties, signed ordering, exact work-limit rejection, nullable and
non-integer fallback, and both completion APIs. Use paired measurements of
large joined inputs that previously spilled the projected row sort.

A fixed-width radix sort can meet the linear input/output bound for a bounded
key count, and a checked dense key span can justify direct indexing. Neither
currently accounts for the native comparison-driven work schedule, including
first work exhaustion and relative order of equal keys at completion. This
strategy keeps the qualified comparison schedule because the contract still
requires those observations. A linear alternative requires a separate exact
accounting and ordering refinement before admission.

The ranking and grouping coordinate test entry points use a bounded additional
participant for their independent optimization fixtures. Each participant owns
its own scratch directory and database handles, and the original coordinate
fixture executes on the calling thread. The future synchronizes completion and
propagates failure before the test returns. This keeps both complete fixtures
within a fixed race-test process budget without changing SQL work admission.

## Group representatives

A cursor COUNT group retains one representative per SQL key equivalence
class and one count per ordinal. The comparator resolves the next ordinal
against the current cursor row. When the existing tree insertion reports a
new key, the cursor copies the representative once into its private owner
and advances the next ordinal. The same key cells and representation of an
equal first key survive the transition, including signed zero and NULL.
An I/O error discards the private key owner and its tree together.

The scratch key extent is bounded by the projected key bytes of unique
representatives plus one bounded record header per representative. An
admitted key contains each bound source coordinate once, so its payload
belongs to the catalog byte allowance. The qualified large route uses
the [paged grouping topology](v3-paged-grouping.md), with one private
cell per group entry and separate count metadata. Small or unqualified
groups can use the native tree. The representative owner admits a small
resident prefix and pages subsequent payload. General GROUP BY uses
source row ordinals and obtains their cells from the source owner's
checked pages.

## Pulling result pages

The public page reader holds one completed SELECT result. Statement
execution uses its existing binding, work and failure guards before the
reader is published. A durable query stages admitted output privately as
it runs, then gives the reader an independent owner and its final labels.
The database and transaction can release their snapshot before the first
page is pulled. A memory-only database preserves its memory-only owner.

Each pull binds to the same immutable output and its current ordinal.
After promotion, the forward-only result owner keeps one checked
byte position for the entire stream. The next frame
position follows from the length of the decoded, checksum-verified
frame. Scratch collection uses exact ordinal indexes when relational
operators require random access.

A pull constructs a complete batch under both a row and byte allowance,
or returns a single row if that row alone crosses the byte allowance.
A row beyond the current batch allowance does not consume its frame.
Only successful delivery advances the position and ordinal. End of
stream returns an empty optional. Closing or moving the reader transfers
or releases its owner and any private files. Rows already delivered keep
independent ownership. A reader follows the caller's single-thread
access contract. Result metadata remains constant beyond its column
labels and page output independent of the number of admitted rows.

The statement entry point applies the same publication contract to
mutations. It allocates the result reader before the statement can commit.
An acknowledged mutation has an affected-row count and an empty stream.
The CLI consumes the statement result through this interface. A statement
failure is reported before any batch can be printed. A later checked
transfer can fail after completed batches have been delivered.
