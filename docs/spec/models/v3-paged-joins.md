# V3 relational execution with paged input and intermediate rows

Design review for GFS-SQL-001, GFS-TX-TABLE-001 and GFS-MODEL-001.
Compose the [relational JOIN binding and evaluation contract](relational-joins.md)
with the [V3 paged SELECT snapshot](v3-paged-select-execution.md) and its
checked file owner, the [lateral scope rules](sql-lateral.md) and
[expression subquery rules](sql-subqueries.md). A committed V3 query with
a relational FROM tree or expression subquery uses one checked snapshot.

| State | Guard and action | Outcome |
| --- | --- | --- |
| Bound arguments | Retain one issued epoch and admit a SELECT lane with shared file access. Resolve the left and right schema through checked catalog pages. Expose both schemas to the ordinary JOIN and SELECT binder. | The ordinary plan owns resolved slots and result labels. Neither source has visited a row page. An admitted zero FETCH can finish here. |
| Sources | Read checked live locators in RowId order. Stage each exact typed row in its source owner. Self joins use the same staged source. A terminal fixed-width product count takes both checked live locator counts without acquiring row payloads. | Ready sources have an exact size. A source fault releases private state and produces no output. |
| Prefix | Borrow a resident row after staging finishes. The stage can retain up to 128 KiB of admitted native row capacity, counting its complete descriptor owner, value allocation capacities and TEXT capacity with its terminator, under the [statement-local shared credit](operator-memory-authority.md#implemented-statement-local-resident-relational-row-admission). | Small stages can finish without acquiring a temporary file. |
| Promote | The next exact row cannot acquire its local and shared resident allowance. Open one private scratch descriptor and append every retained row in encounter order. Settle the new row after the prefix and release the resident payload. | The completed stage owns frame offsets by encounter ordinal. It does not return to resident mode. A partial write releases the private staged relation. |
| Join | Use the ordinary matcher, key order, NULL extension and guarded output admission on the two source owners. Append the complete admitted intermediate row or use the existing terminal cardinality witness. | The JOIN output has the ordinary encounter order, work, cell and payload extent. It is complete before evaluating a downstream filter, projection or result window. |
| Derived operand | Bind its SELECT in the ordinary local or lateral scope. Execute the prepared SELECT when its operand is demanded, with a paged result owner for the accepted rows. Apply DISTINCT, ordering, OFFSET and FETCH before the bag can supply the next operator. | The completed result owns the exact visible cells and encounter order. Retire the operand after the consuming stage. |
| Dependent operand | Admit the next supplying row to the statement work counter, then install its active correlation frame. Execute the right SELECT and finish its private result before testing ON or USING. | Consume matching candidates in order or admit the ordinary NULL extension. Release the right result and frame before advancing left. Small right results use the same fixed resident prefix as other private relations. |
| Describe expression subquery | Bind every reached syntax occurrence and retain its checked shape. Describe the source, binder and window even when a short-circuited expression will never demand the subquery. | A checked plan records scalar cardinality mode, existence mode or membership comparison domain. |
| Demand expression subquery | Execute the prepared occurrence once with the statement work and source owners. After SELECT completes, apply the scalar cardinality guard and ordinary total retained result row and payload checks. Prepare membership by excluding NULL ordinals and sorting through the ordinary comparison. | Repeated evaluations of the occurrence use the completed bag, its NULL witness and its sorted ordinal keys. Existence retains only presence. Rejected state is private to the statement. |
| SELECT | Replay the intermediate through the ordinary prepared evaluator. Route its value reads through the checked private owner. Run only on the owning thread while this scratch is borrowed. | Return owned final SQL rows, preserving the ordinary predicates, aggregate, ordering and window rules. |
| Rejection | On a rejected page or private frame, I/O error, size overflow, SQL error or exhausted allowance, release all unpublished owners. | No catalog, epoch, WAL or transaction contents change, and no prefix result is exposed. |

A spooled source borrows its complete cached row only during a call. Its cell
reads copy into caller-owned scratch so a second read may safely acquire
another ordinal. Classify that physical copy as an ordinary borrowed leaf
until an expression or result takes its logical ownership. Debit dependent
TEXT copies at the original ownership boundary, after reached comparisons
or result-byte checks. Eager row predicates pin one completed decoded row
per reached source and ordinal through their borrowed-field comparison.
Repeated references borrow the same pin. Retained computed TEXT still
uses the original predicate allowance. Resident sources lend cells until the last evaluated stage
retires their owner. A spooled row is checked against its declared width. Offsets and
row count are established before dependent reads. Scratch owners never
enter the catalog or supply a snapshot or durable byte. SQL work accounting
excludes physical scratch transfers and uses the ordinary matcher and output
admission, including first SQL failure. Scratch acquisition and I/O can
return an earlier physical error. Query memory for row payload is bounded by
the largest admitted rows and their encoding buffers, independent of input
cardinality, plus the fixed resident prefix allocation for each active owner.
Frame coordinates use the [checked private directory](v3-private-sql-rows.md#paged-indexed-coordinates),
with constant resident storage and linear scratch extent. Key metadata
can retain linear space in the admitted source or stage rows. Downstream
executors retain their ordinary bounded metadata and final results.

Indexed promoted operands and intermediates admit the
[bounded relational transfer windows](v3-private-sql-rows.md#indexed-relational-transfer)
under their existing private frame quota. Forward-only result owners retain
their direct transfers. The statement completes the indexed stage before
its dependent operator borrows the rows. Row and directory admission use
the exact same logical frame boundaries and private coordinate checks.
The transferred portion and admitted encoded tail jointly own the frame
bytes until the stage retires.

## Fixed-width typed source batches

The complete checked nonnullable BIGINT source need not encode a row tag,
width, or frame checksum for each encounter ordinal in scratch storage.
The already bound source schema fixes its width. After the ordinary resident
prefix reaches its allowance, use the same checked fixed-width cell pages as
the private ordering and membership operators. The source's exact completed
row count owns each admitted prefix of the cell extent. A private page
retains its block identity, capacity and checksum, independently of any
persistent page coordinate. The private page bytes encode canonical signed
coordinates through the explicit little-endian codec. No persistent format
or database authority changes.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Complete source row admitted by the cursor and within the ordinary resident allowance | Keep the existing resident row representation. | Short, empty and mixed-source shapes retain the ordinary route. |
| Dense source prefix requires promotion | Admit the fixed width and the maximum checked source cell count before allocating the private page windows. Copy every resident row in encounter order into its corresponding run of cells. | The same completed prefix; retire its resident owners before evaluating further rows. |
| Reached complete dense row after promotion | Borrow the checked signed stream or span that the source cursor has validated. Decode once into fixed-width native scratch where needed, append its contiguous cells across checked page boundaries and advance the private row count only on complete success. | Immutable source row at its original encounter ordinal, with ordinary primary identity and monotonicity checks unchanged. |
| Borrow row or cell from completed source | Check its admitted ordinal and width and read all cells of that exact row using the private page owner. Cache that complete typed row until the next requested ordinal. | Ordinary BIGINT cells, including signed extremes, borrowed or copied at the existing expression boundary. A failed transfer publishes no cached row. |
| Rejection or completion | Release every private window, backing descriptor and row cache. | No database changes, incomplete intermediate or surviving source borrow. |

An indexed dense source's cursor checks its row, cell and payload allowance
before yielding each row. Its fixed-width private pages admit at most the
existing one-million-row and thirty-million-cell bounds. A promotion that
cannot acquire the optional typed page owner may use the ordinary checked
row spool before copying any prefix data. Once a representation accepts a
prefix, transfer failure rejects the statement. A span operation checks its
entire cell interval before deriving addresses. A read or write across a page
boundary may change private scratch on physical failure; the source publishes
its row count or cached ordinal only after all cells succeed. It does not expose
partial data. A page eviction checks the block identity and checksum on the
whole reloaded page. A current resident page is still the exact private owner.

For R admitted rows and W fixed lanes with R·W <= the cursor cell bound,
promotion and later staging each visit O(R·W) cells overall. An encounter
ordinal identifies the row's first cell by checked multiplication, and both
read and append work are O(W) with at most ceil(W/P)+1 acquisitions for a
page capacity P. Sequential transfer is O(ceil(R·W/P)) pages plus the
bounded resident tail. Arbitrary access can fault O(ceil(W/P)+1) pages per
row. The page-presence ledger has one bit per possible page, fixed by the
admitted maximum before source traversal. Resident transfer windows and the
one decoded row remain bounded independently of R. The total retained scratch
extent is O(R·W) cells plus page headers and a partial page. The ordinary
fallback copies at most the resident prefix after acquisition failure, without
repeating checked file traversal. Mixed, nullable and forward-only sources
continue to use the ordinary row owner. Scratch I/O, allocation and
corruption errors retain their own physical outcomes. Logical SQL work,
comparison debit, first SQL failure, match order and result limits remain
with the same matcher and downstream evaluator.

Verify complete span operations through partial page tails, page eviction,
empty spans, signed extrema and out-of-extent writes before address derivation.
Compare memory and durable queries for spilled dense sources, repeated
self-joins, consolidated sources and existing generic fallback. Measure
latency, process memory and scratch writes against the preceding source.

## Fixed-width pair coordinates

After both named, committed operands have completed their ordinary checked
staging, an independent INNER or CROSS JOIN with exclusively nonnullable
BIGINT columns can choose a private pair-coordinate owner. Both exact
source owners live in the statement catalog until every dependent operator
retires. Coordinates refer only to those immutable sources. Require no
additional merged column, private transaction source or dependent
correlation. Consider the strategy when the product's upper extent can
exceed the ordinary resident row allowance. Failure to acquire its optional
fixed cell windows before matching leaves the ordinary row owner.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Admit indexed pair stage after complete source staging | Bind both original source owners and reserve a checked private cell extent under the ordinary JOIN row and cell limit. | Empty pair stage, no temporary row frame. |
| Visit candidate or match | Keep the ordinary matcher, candidate order, comparisons, right permutation and work. An accepted pair must fit the original JOIN row and cell allowance. Charge the original width before publishing its coordinate. | Both zero-based source ordinals fit their immutable source counts and each 20-bit field. One private signed cell owns the two packed unsigned coordinates. |
| Consume completed intermediate | Check the reached packed cell, both ordinal bounds and the requested lane against its original source. Resolve a full row only when the consumer demands a complete owning row. | The original selected typed cell, representative and match encounter order. |
| Rejection or completion | Retire the pair cells before releasing the named operands. | No retained source borrow, published row or database mutation. |

Nonnullable BIGINT schema and completed checked source staging establish
the same fixed payload fact as the ordinary packed resident matcher: every
cell uses nine logical bytes, each contributes zero TEXT-byte debit, and
the original one-million-cell limit is below the 64 MiB intermediate
payload limit. Hence no per-match payload read or separate byte-budget
subtraction is needed. The ordinary row-count failure still precedes the
width work debit. No aggregate, filter, projection or output window runs
before the complete matcher succeeds. A demanded lane must still be a
BIGINT; reached source, private coordinate and scratch faults reject
execution. Physical scratch reads of unused payload can disappear, and
any remaining transfer failures occur at the reached physical action,
separate from the preserved first logical SQL failure.

For M accepted pairs and W output columns, the pair stage uses O(M)
private cells and fixed resident page windows. Appending a pair uses
constant physical coordinate work and no O(W) payload copy. A lane read
has a checked pair lookup and a source lane lookup; a full row read visits
W lanes. Matching and source staging retain their original bounds,
including the right-key ordering and immutable source extent. Outer,
nullable, generic mixed-width, direct private transaction and dependent
shapes preserve the ordinary row stage. The independent pair pipeline
below admits bounded private derived and joined operands. The optional
acquisition either installs an empty owner or leaves the ordinary route,
without replaying input.

### Independent pair pipelines [I]

The pair coordinate strategy can consume an already completed independent
derived or joined relation as well as a named source. Retain the same
nonnullable BIGINT, unmerged INNER or CROSS contract, no active correlation,
and no direct transaction-private source. A pair stage can reference children
with depth at most two, producing a maximum three-level coordinate tree.
The planner considers the previous product upper bound for named-only
operands. With a private operand it additionally requires at least one source
extent beyond the dense resident output-row allowance. The conservative
selection avoids allocating retained child owners for short derived windows.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Both operands complete, immutable and cost-admitted | Keep named rows in the statement catalog. Move private operand owners into stable exclusive owners only after allocation of each destination succeeds. | The same valid complete source bag; allocation decline leaves the ordinary materializing matcher with the already prepared operands. |
| Coordinate preparation succeeds | Bind the retained source addresses and depth; use the ordinary matcher with its original row/cell limit, comparison order and work counter. | Each accepted pair owns the same checked two source ordinals. No SQL work charge is removed. |
| Coordinate preparation declines | Use the ordinary complete-row emitter against the same staged sources. | No repeated scan or logical work; private owners retire at the original child boundary. |
| Nonempty complete pair stage | Transfer exclusive ownership of the private child sources to the coordinate parent; named children are borrowed through the statement catalog. | Immutable source owners remain reachable until the last downstream demand. |
| Empty complete stage or rejection | Retire the unused coordinate state and private children, or discard the entire unpublished stage on failure. | Empty ordinary stage or original error, with no dangling read. |
| Read a lane or complete row | Check the reached coordinates, visit the containing child for a lane, or split the output span and copy each checked child row for a full dense transfer. | Original typed cells, result order and failure accounting. |

Child ownership does not cross the statement, cache lane, or public result
boundary. Pair admission retains original logical width work and preserves the
first logical SQL failure, with private physical-transfer failures reported at
their actual reached operations. All persistent row and schema checks precede
this strategy. An admitted depth D is at most three. For M pairs, W lanes,
and source-stage cardinalities and extents M_i and B_i, preparation retains
O(M) coordinate cells and the admitted child owners O(sum(M_i + B_i)) rather
than an additional O(MW) payload. The total retained child tree has at most
2^(D+1)-1 nodes plus named owners. A single lane traverses at most D checked
coordinate lookups and native signed keys do not box values at each level. A
full dense copy traverses at most that bounded tree and visits W cells.
With P coordinate cells per page, the sequential append writes O(ceil(M/P))
coordinate pages; an arbitrary lane lookup faults at most D coordinate pages
plus the ordinary reached leaf row decoding. A leaf of width W_i faults at
most ceil(W_i/P)+1 dense cell pages or one ordinary bounded row frame. A
complete row demand visits at most one coordinate page per reached tree node
plus those leaf row decodings, with W leaf cells in total. The retained child
scratch extents remain bounded by their ordinary complete-stage owners. Output
matching and coordinate writes preserve the ordinary bounds; an allocation
decline adds only bounded owner preparation. The original global SQL work and
row/cell limits cap every stage. Resident row
leases remain held until their actual owner's last demand retires. Verify
broad and short nested joins, zero resident credit, both association orders,
empty and duplicate inputs, projection errors, and depth fallback. The
[paged native JOIN and pair pipeline tests](../../../tests/engine_tests.cpp)
exercise this ownership and compare complete results and first failures with
the ordinary memory executor, including fragmented small primary sources.

### Terminal SUM proof over a completed pair stage

An independent named INNER equijoin can retain a bounded private fold
proof while emitting its ordinary pair coordinates. Require the existing
pair strategy and resident signed right-key matcher, at most 16 right
rows, and a single equality whose original right column is the sole GROUP
BY key. Every source lane is nonnullable BIGINT. The consuming SELECT may
project that key, COUNT(*) and direct SUM of the same original left lane,
with ordinary result ordering. Reject WHERE, HAVING, DISTINCT, ranking,
correlation, existence and result windows from this proof. Binding and
the original operand, matcher and pair admission remain authoritative.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Empty admitted pair stage | Allocate fixed inline proof slots. During the existing checked right-key reads, associate each right ordinal with the slot for its exact signed key. | At most 16 distinct groups; duplicate right keys share a slot. No new read or SQL charge. |
| Successful ordinary pair append | Inspect the already resident or fully decoded cached left row of the matcher probe. If the required checked lane is unavailable, retire the entire proof. Otherwise update that right key's count, first emitted pair ordinal, and sequential signed subtotal; retain the first one-based overflowing member position without raising an error. | Each slot describes the exact encounter-ordered prefix of accepted matches. The coordinate owner and all original admissions are unchanged. |
| Complete ordinary matcher | Require complete proof coverage of emitted pairs. If absent, keep the ordinary membership stage. Otherwise the ordinary grouping operator collects the same representative and count using its original comparison strategy and debit. | Group cardinalities and representatives preserve the original sorted group traversal; membership links or spans are unnecessary. |
| Exact representative and cardinality at group emission | Bind the slot's latent SUM outcome to that group for the duration of its evaluation. Preserve ordinary direct key and COUNT evaluation. | At each direct SUM demand, charge two work units per member through the recorded first overflow (or all members on success); an insufficient budget precedes the overflow. Return the checked total or the original BIGINT overflow. |
| Reject or retire | Release the private stage, including its proof. | No partially published group, result, or retained source borrow. |

SUM uses the ordinary checked addition sequence, including intermediate
overflow before a later canceling value. Capture neither spends work nor
raises a latent arithmetic error ahead of matcher completion, grouping,
an earlier group or an earlier projection. No speculative scratch read
or deferred transfer is introduced. Proof capture borrows only the complete
row decoded by the existing signed probe, or its checked resident row;
no borrow survives a pair append. Reached physical faults are still
reported by the original pair stage and grouping traversal. Redundant
member replay and source lane transfers disappear through this retained
checked value, as for the pair strategy's physical-transfer contract.

For R right rows (R <= 16) and M accepted pairs, proof preparation does
at most R squared signed comparisons without I/O, and capture adds O(M)
constant-time scalar operations. The subtotal witness stores O(R) values, bounded
independently of M; each group binds its proof with at most R comparisons.
The pair stage still retains O(M) coordinates and the original bounds.
Grouping preserves its ordinary comparison schedule and uses cardinality
storage without O(M) member links; direct SUM demands need no member
traversal. The unadmitted or retired proof adds at most the reached
capture prefix, then uses ordinary grouping without repeating the JOIN.

#### Replay only changes of comparison topology

For the same complete terminal SUM proof, at most 16 distinct matched
keys acquire representatives. The qualified grouping map inserts a new
representative once, in its observed match encounter order. The topology
does not change during an existing-key lookup. Every repeated lookup of
the same signed key within that topology has the same comparison pairs
against the existing representatives and the same one-unit debit per
comparison. The existing qualified paged-group trace establishes the
native map's comparison law on both resident and paged group indexes.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Accepted ordinary pair, terminal proof active | On the first match of a group, retain its bucket ordinal in the fixed insertion sequence and start the next topology interval. Otherwise increment its repeat count in the current interval. | Exact first encounter of every representative and complete multiplicities between successive insertions. All original pair coordinates, caps and match ordering are retained. |
| Entire ordinary JOIN succeeds | Privately replay the insertion sequence through the qualified signed-key `std::map` using its ordinary indexed lookup. For each topology interval, perform one existing-key lookup per repeated key and multiply its observed comparison debit by the exact repetitions, with checked budget arithmetic. | The original comparison topology and exact total grouping debit, representative identity, count and ordered keys. No source or pair scratch read is needed for this proof. |
| Complete proof fits the remaining work | Settle the grouped comparison debit before the first group demand, then emit the ordinary group descriptor and representative with the already proved direct SUM outcome in ascending key order. | Same first reached projection, aggregate, overflow, row/cell limit and result-order behavior. |
| Optional allocation declines, work proof exceeds the allowance, or phase extent is inconsistent | Discard the private replay without touching statement work or output. The original complete pair stage remains available for ordinary collection. | Original prefix replays until its exact first error or ordinary result. |

The interval multiplicities can be consumed in any order only within the
unchanged comparison topology. No predicate, aggregate, projection or
output runs during the admitted collection. A successfully admitted total
proves that every original comparison prefix fits the remaining work; a
declined proof uses encounter-ordered grouping to settle the exact failing
prefix. Cumulative capture requires no allocation, source read or SQL
charge. It records only checked emitted pairs and is discarded with a
declined terminal proof. Omitted pair-key transfers refer to the immutable
private stage's previously checked values; reached physical reads at group
projection retain their ordinary diagnostics. The proof does not replace
the pair-stage owner, whose complete coordinates remain available for
fallback and ordinary representative reads.

Let G be the number of matched distinct keys (G <= 16) and M the match
count. The witness stores one insertion sequence and at most G squared
repeat counters, fixed within the existing right-key cap. Capture adds
constant work per match. Successful collection visits at most G squared
key/interval combinations, with O(G² log(G+1)) comparison work and O(G)
temporary native map nodes. It avoids O(M) pair-key transfers and bucket
updates during grouping. A declined attempt is bounded by the same small
replay, followed by the unchanged ordinary O(M log(G+1)) collection. The
pair-coordinate retained extent and all original source staging and
match bounds remain unchanged. The ordinary route remains authoritative
on unqualified libraries and every unadmitted expression or source shape.

#### Complete terminal fold without member coordinates

[I] The exclusive terminal consumer above never reads a nonrepresentative
pair when its fold and charged grouping replay are complete. A second mode
of the same pair owner can therefore retain only the first accepted pair
coordinates for each grouped key. Admission requires both completed operands
to own checked dense nonnullable BIGINT rows, and the same bounded signed
matcher and terminal projection binding as the existing fold. The matching
stage must already have selected pair storage. All other admitted pair
consumers keep their ordinary indexed coordinate owner, including a partial
optional fold whose source cannot guarantee a checked lane after each probe.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Empty terminal pair owner, dense operands and existing qualified bounded matcher | Establish the fixed fold slots and choose the representative-only coordinate mode before collecting any right keys. | No temporary pair-coordinate pages are opened. The ordinary left and right source owners remain complete and live. |
| Checked right key collection | Associate each admitted right ordinal with its exact signed key through the common fold operation. | Every right ordinal is bound once. The fixed right-row cap bounds both distinct keys and all topology intervals. |
| Accepted ordinary pair | Check both source coordinates, ordinary row/cell cap and logical work in the existing order. The exact signed probe has already checked and cached the complete dense left row. Borrow the SUM lane from that same row and update the common fold with its accepted encounter ordinal and encoded source coordinates. | Counts, first representative coordinates, topology frequencies, signed subtotal and first overflowing member retain the same checked match prefix. No per-match coordinate is retained after its fold update. |
| Completed matcher | Reconstruct the exact qualified grouping-map comparison debit on the common bounded topology replay with the remaining statement allowance. Check each comparator before entering its next comparison and every multiplicity before the next insertion period. Each replay product and accumulation remains checked. | The ordinary grouping phase charges the complete debit before any group projection. If the debit exceeds the remaining work, the ordinary step-limit diagnostic is reached before any group evaluation. A map allocation failure retains the ordinary grouping limit outcome. |
| Sorted group projection | Resolve only the retained representative coordinate, and use the same direct key, COUNT(*) and proven SUM evaluation with original work and overflow order. Ordinary output ordering and publication follow. | No consumer can demand a nonrepresentative ordinal or a missing projected lane under the admitted binding. An inconsistent private proof or coordinate rejects before exposing a result. |
| Reject or retire | Release the fold and its borrowed sources with the statement. | No discarded scratch state, partial output or persistent change. |

Each accepted pair is reached only after the same scalar signed matcher has
admitted its left key and compared the exact right key. The dense row owner
keeps that checked left row in immutable resident storage or its current
decoded row cache for every immediate matching pair. The matcher cannot
advance to another left row before completing the current run. The fold
record cannot decline within this admitted domain. The direct terminal
binding excludes filters, ranked or sliced result windows, arbitrary
expressions, other group keys, other SUM lanes and dependent operands.
Consequently the later aggregate evaluation uses the retained SUM proof and
never traverses group members. The representative may still resolve its
ordinary source cell, preserving physical faults at the same reached demand.
The pair stage has only private checked data, and omits the physical I/O
associated with an unconsumed coordinate stream. SQL work, encounter order,
logical failure precedence and final output remain unchanged.

The complete stage has two exclusive replay outcomes. A statement allowance
failure rejects at the reached grouping phase before a later topology change
can allocate another node. Successful topology reconstruction settles its
exact comparison debit once. Only an ordinary coordinate-backed proof may
decline and replay on allocation failure, because it still owns every member.
The representative-only stage requires its grouping map, so a reached node
allocation failure propagates through the existing statement allocation
boundary and returns the ordinary private limit outcome.

For at most R = 16 right rows, G distinct matched keys and M accepted
pairs, matching remains the original signed-key strategy and all M accepted
pairs pay their ordinary row/cell and equality charges. Each accepted pair
updates fixed fold state in constant time. Coordinate retention becomes
O(G), grouping topology replay remains O(G squared log(G+1)), and pair
scratch I/O becomes zero. Source preprocessing, source scratch extent and
checked input visitation are unchanged. The ordinary indexed pair owner
remains available to unsupported consumers before any matcher traversal.
The proof-only mode avoids a speculative attempt followed by repeated
source scans. An empty match sequence retires the stage as before. The
bounded topology and source-coordinate guards remain mandatory on adversarial
duplicates, sparse keys, skew, signed extremes and fragmented source rows.

The [native engine witnesses](../../../tests/engine_tests.cpp) compare sixteen
right ordinals and the seventeen-row fallback against the ordinary in-memory
executor. They include duplicate matches across the coordinate resident window,
unmatched signed extremes, repeated SUM and descending result keys. The exact
comparison replay oracle charges the ten-million-step boundary and the next
rejected group key. A sixteen-row duplicate dimension still rejects over the
ordinary intermediate cap. Separate cases exercise intermediate signed
overflow and ordinary WHERE fallback.

## Fixed-stride named BIGINT sources

The committed named-source cursor can admit its complete nonnullable BIGINT
schema and a canonical inline row width. Preserve the ordinary checked
live-row traversal, metadata and byte/visit allowances and primary
identity observation. The resident prefix still owns ordinary boxed rows.
After promotion, the stage admits the cursor's complete checked inline
cell stream or its complete decoded signed lanes before advancing again.
Use the existing checked private frame encoding, checksum, append extent
and transfer windows. No input borrow survives the append.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Dense committed named source | Admit the exact width and synchronous cursor storage before traversal. | One fixed frame stride equal to the existing frame overhead plus nine bytes per cell. |
| Append reached row | Check the original row allowance, update the source's same identity and primary order witness, then write the ordinary encoded frame from the complete signed input. Check each published offset against the ordinal's checked stride product. | The ordinary typed payload and encounter order. No indexed frame-offset page is needed for this format. |
| Borrow a row | Resolve its checked stride coordinate. Validate the complete frame extent, checksum, degree and BIGINT tags using the existing spool decoder. Decode its signed lanes into one reusable owning scratch vector. | Lend a requested BIGINT through caller scratch, or construct the demanded complete owned row. Later reads cannot invalidate an earlier caller's scratch. |
| Unadmitted shape or physical failure | Use the ordinary source before scanning if its schema or width declines the strategy. Otherwise reject any reached checked source, append, extent or spool decoding failure. | Same logical row admission, no published state or unvalidated borrowed data. |

For N rows and W columns the dense source uses O(NW) private frame bytes
and fixed transfer windows after its existing bounded resident prefix.
It removes the O(N) separate coordinate directory and the per-row boxed
allocation after promotion. Frame validation and copying remain O(W);
subsequent lane borrows of a decoded row take constant physical work.
Checked non-inline record decoders remain available on the cursor for a
reached image that cannot bind its canonical stream. Declined table
widths, heterogeneous/nullable schema and transaction-private sources
retain their original staging and decoding.

The joined table tree is staged in operand order. A parent needs at most
its two intermediate children. Any finished child of an active ancestor
may remain open through execution of its sibling, under the 64-source
bound. Each cursor inherits the paged SELECT page and visit allowance.
For a complete tree, named spool payloads are bounded by the snapshot's
catalog extent and one header per staged row. At most 63 intermediate
owners can coexist, each with a bound of 64 MiB plus 12 bytes per
admissible intermediate row, plus its separate bounded offset extent.
Closing a child intermediate releases its payload and coordinate owners.
Named input owners remain available for
later invocations at the same epoch and retire with the statement. A fixed
product count can use a staged source size or its earlier checked directory
count. If payload demand follows a directory count, reopen traversal with
its remaining page allowance.

The existing admitted source and nested SELECT limits bound live owners.
At most one private result per dependent invocation is visible to the
matcher. The statement-wide expression-subquery limits retain at most
100,000 rows and 64 MiB of typed values. Check the original bag's row count
and bytes before discarding membership NULLs, at the same boundary as the
ordinary route. Sorted membership stores an ordinal per non-NULL value and
borrows checked cells for each comparison. Sorting and binary search retain
the same logical comparison order and debit as the ordinary row sort.
Qualified comparison work uses the reviewed native library implementation.
For other native libraries, the typed ordinal carrier enters the same
algorithm as the ordinary owning row.

Expression subqueries never borrow active LATERAL captures. The immediately
enclosing derived SELECT may use captures according to its original prepared
plan. The snapshot owner and transaction read observations cover both
independently. The existing private transaction route supplies uncommitted
rows through its transaction-local authority.

## Transaction-private sources

The transaction retains one pinned V3 epoch and its currently admitted table
overrides. An override owns a complete logical version of a table, including
its schema and the increasing live RowId order, for one synchronous SELECT.
A table name resolves to its exact override first. A name without an override
resolves from the original committed epoch. A private CREATE supplies its
schema and empty row sequence even when the name is absent from that epoch.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Bind an overridden name | Borrow its checked schema and row owner from the transaction. | The ordinary binder resolves aliases, slots and types without faulting source rows. |
| Bind any other name | Resolve the metadata through the pinned file owner. | Use the same committed source admission as an ordinary V3 SELECT. |
| Demand an overridden input | Use the override's checked cardinality and fault a row at its live encounter ordinal when its cells are needed. | JOIN, SELECT, derived, LATERAL and expression subqueries all read from the same private source owner. One decoded row is retained for repeated cell access. |
| Optimized source admission | An overridden name carries its transaction-private authority. | Preserve ordinary checked evaluation for it. Committed range caches, index probes and segment witnesses apply to their own committed owner. |
| Reject or return | The ordinary work, data, and output checks finish or reject the statement. | A SELECT keeps the transaction's earlier staged rows and observations. A successful owning result or page reader owns its delivered values independently of the borrowed override. |

An override lookup has statement scope. The transaction thread retains the
overrides until the executor returns, and the caller serializes any shared
file reads. A checked physical row failure leaves the override and earlier
writes intact. Zero FETCH still binds its complete shape and skips source
rows. Retained schema is bounded by the existing table limits. No duplicate
staging is needed for an overridden table. A field lookup uses a checked
read on cache miss and the ordinary typed cell semantics.

## Filtered global group

A global aggregate over a generic paged relation with a WHERE predicate
collects the strictly increasing encounter ordinals of its selected input.
An initial contiguous range uses two coordinates. The first gap normalizes
the first selected ordinal to zero and promotes the preceding range and later
coordinates through the same bounded private offset directory. The scan
tests each predicate in encounter order and settles its work before recording
membership. The native signed predicate keeps its existing bulk debit and
the identity-prefix case of the resident implementation. An empty selection
carries no coordinates. After selection,
HAVING and projection read member ordinals in the original order, and any
ranked projection retains the same directory through evaluation. The
physical directory may fail during admission or replay. It contributes no
SQL step charge. The existing typed aggregate strategies and resident
parallel membership retain their separate admission rules.

For `N` input rows and `M` selected rows, the directory admits at most `N`
coordinates. Collection takes `O(N)` predicate visits, writes at most `O(M)`
coordinate bytes and retains one fixed prefix and a bounded number of pages.
Replay takes one checked lookup per visited member, with cached page windows
for sequential visits. Each coordinate stays within its immutable source's
row count. No aggregate input payload is copied by this membership directory.

A filtered named cursor retains the same membership as a sparse bitmap of
live encounter ordinals. It checks the existing qualifying row limit before
recording a bit. The first 64 words and the current later word remain resident.
Only completed nonzero later words enter the private checked cell store. A
predicate or qualifying-extent error found during selection takes precedence
over a deferred scratch write error. Replay rewinds the same cursor, fetches
the next original row, then consults the corresponding membership word. It
loads a word at the first row in that word and stops at the original final
selected row or an earlier consumer stop. An unfiltered replay needs no
bitmap, and an empty replay needs no cursor rewind.

For `N` visited rows, the cursor bitmap retains a fixed inline prefix, one
pending word and a bounded page cache. It uses at most `ceil(N / 64)` words
of scratch extent, writes at most once per occupied word and loads at most
once per visited word on each replay. Unwritten words read as zero. Neither
the scratch representation nor replay changes the charged logical predicate
work, cursor visit budget or cursor error order.

## Fixed-width execution cells

Large window rank results and the signed right JOIN key cache own private
fixed-width pages. Their calculations keep the original comparator and
charged comparisons. A qualifying expression membership sort keeps the
admitted non-NULL ordinals in private fixed-width pages through sort and
replay. Small or unqualified sorts retain their ordinary comparison strategy.
Membership search reads the same midpoint sequence against the same checked
value bag and preserves NULL handling and equality charges.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Admit a fixed logical extent under its operator limit | Create a fixed set of resident page windows and a bounded written-page map. | No shared file or catalog mutation occurs. An unwritten page denotes zero cells. |
| Demand an admitted index | Borrow the matching cached window, or replace a window after transferring its dirty bytes to exclusive private scratch. | Read a written page using its checked position, identity and checksum. Initialize an unwritten page with zeros. |
| Fill a cell | Encode its signed bits in little-endian order and mark the acquired window dirty. | The next admitted lookup sees this exact value. Arithmetic and page ranges are checked before transfer. |
| Reject or retire | Release every window and the unlinked descriptor. | Physical failures abort only private execution. No scratch write contributes SQL work or needs a durable flush. |

For `C` logical cells the scratch extent is at most `O(C)` bytes and can be
sparse. The written-page map uses one bit per page and is bounded by the
admitted one million cells. Each lookup can transfer one bounded page in
and one bounded page out. The resident decoded data consists of a fixed
number of pages, independent of `C`. Large durable JOIN, window order and
membership on a reviewed native comparison implementation also supply their
mutable ordinal sort through the fixed-width owner. Initial ordinals are
the admitted input in encounter order. The random-access iterator loads ordinal values by copy
and resolves algorithm moves, assignments and swaps through checked pages.
The sort and binary lower bound invoke the same comparison strategy and
keep the same operand sequence, tie breaking and work charges as the native
vector path. The reviewed introsort uses different heap construction for
arithmetic values. The page iterator has an arithmetic value type for
JOIN and window permutations, and a non-arithmetic value type for ordinary
row carriers in ORDER BY and expression membership, so its depth fallback
has the corresponding reference trace. Only the reviewed native implementation
admits this representation. Small, resident, worker-count and unqualified
paths use their ordinary vector. A trace oracle compares the ordered pairs
of ordinals visited by the native sort and search, including equal-key
inputs. Ranking reuses its permutation owner for each nontrivial window specification.
An ungrouped window collects WHERE-filtered source ordinals in increasing
encounter order and uses the same range or checked directory as a filtered
global group. The subsequent sort reads those ordinals through that owner.
Grouped window representatives can arrive in any source-ordinal order.
The operator retains a small resident prefix and promotes a larger list
to fixed-width pages. Each ordinal remains within the input extent, and
the empty global group uses a dedicated negative encoding. The projection
and rank phases replay the same representative order. A promotion or page
fault can abort private execution before emitting a result.

A RIGHT or FULL JOIN keeps one bit per admitted right row. A successful
candidate output sets its right ordinal's bit at the original evidence
boundary. The final unmatched pass reads bits in encounter order and uses
the existing NULL extension. Small and resident stages keep packed words.
Above the durable admission threshold, those words use the fixed-width
page owner. The bitmap contributes no SQL steps. Its byte extent is linear
in the number of admitted right rows divided by the packed word width.

## Checked source witnesses

### Native metadata and projected row ownership

Each relational statement binds a named source at its ordinary point of
demand. A native named cursor can use the database's existing
[checked binding cache](v3-paged-table-read.md#reusable-native-select-binding)
within the same admitted SELECT lane as scalar SELECT. Its schema and SQL
column owner are immutable. Each cursor, including an independent projected
operand for the same name, keeps its own row traversal and original page
and visit allowances. Its metadata reuse follows the ordinary cursor's
health, canonical name, exact epoch owner and charged metadata checks.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Demand a native named source | Complete ordinary cursor binding or reuse an admitted binding with its original metadata debit. Share the cursor's immutable SQL columns when describing the source. | One private relational table descriptor and independent cursor. |
| Demand a private overlay | Use the checked overlay schema and its independent row owner. | The ordinary overlay path and no borrowed native binding. |
| Visit an independent projected range | Reuse a single private row destination on each projected cursor step. Consume its values before the next step. Copy only matching projected rows into the owning candidate stage. | The same checked lane sequence, admission, encounter order and strictly increasing-key witness. |
| Inversion, rejected read, admission failure or expired metadata | Discard the speculative candidate stage or report the ordinary reached error; the source cursor's checks and ordinary fallback remain authoritative. | No newly reusable range proof or partial output. |

For `M` metadata page requests, `C` columns with `B` name bytes and `W`
distinct requested lanes, compatible repeated binding shares an owner in
constant auxiliary space and avoids `O(M)` metadata reads and `O(C+B)`
schema decoding. The existing bounded metadata cache still owns at most
four entries. It does not retain source rows. Each completed operand
traverses the same live locators, reaches the same requested blocks in the
same order and consumes the original SQL work from its live and selected
counts. Reusing the private row allocation retains at most `O(W)` cells
and removes per-row allocation growth for native inline and segment lanes.
The ordinary decoder can allocate its result for a non-inline record.
The selected rows and any failed speculative prefix keep their original
bounds; no proof of an unrequested consolidated lane is inferred.

A small named dense source can reuse the complete checked row sequence
through the same native binding entry. Admit an exact registered fresh
owner with at most 128 possible RowIds and 16 NOT NULL BIGINT lanes,
without rewinding, projection or transaction-private replacement. Reserve
the bounded optional capture before walking the ordinary source; record
all checked native cells and original live RowIds in encounter order,
including the last locator placement. Publish only after the ordinary
cursor reaches its checked end. Retain the actual directory and data page
debit, original visit and decode allowances and complete catalog extent.
An allocation decline, incomplete capture or reached source failure cannot
publish a witness.

A later fresh named materialization may reuse the completed entry only
under the identical retained file/epoch and descriptor, healthy owner,
schema and sufficient original allowances. Settle the exact retained page,
row, cell and resident extent and transition the cursor to its ordinary
ended state before lending the immutable native cells and live identities.
The statement retains the entry through its cursor and borrows
those cells in encounter order. The ended cursor and same remaining page
allowance preserve any later staged primary lookup. No SQL work charge, comparison, output or match path
changes. An incompatible owner or allowance stays fresh and walks the
ordinary source; no input beyond the original admitted sequence is lent.
Capture requires O(RC) work for R live rows and C lanes, and
the entry retains at most 128×16 signed cells and 128 RowIds (17 KiB of
payload capacity) within the existing four-entry, per-lane binding cache.
Reuse avoids the earlier checked page reads; failed capture adds at most
that fixed bounded storage and traversal. Each new epoch has a separate
binding and proof.

A completed small dense binding may also be borrowed directly by the named
source stage [I]. After ordinary cursor reuse admits its exact row, cell, byte
and page extents, validate the row sequence extent and, where needed, the
increasing live RowIds and signed primary monotonicity. Retain the borrowed
spans through the cursor's immutable binding owner. The completed stage cannot
append or promote this representation; it resolves cells by checked ordinal
and uses the borrowed RowId order for staged primary probes. The binding's
payload already belongs to the bounded lane cache, so no additional resident
row lease or private spill is needed. A cold incomplete capture and any cursor
reuse decline keep their original materializing routes. A successful borrow
has O(R) validation work for R live rows, O(1) statement-owned span metadata,
and O(1) cell reads; a primary lookup uses O(log(R+1)) identity comparisons
before its existing checked row probe. The cursor is declared before the row
stage and retires after it, including on exceptional unwinding.

An unmerged source with a unary signed primary key can witness the
ordinary monotone range strategy. While reading checked rows, compare live
keys strictly in encounter order and abandon the witness at the first
inversion. A consolidated prefix followed by delta rows does not supply
this witness. Bind the eligible equality and range once through the
original checks. Resolve boundaries through the checked row owner and
settle the existing direct range or key-prefix work before projection.

An unconsolidated named source may admit the ordinary unary primary-index
equality. Retain the checked live row identities in increasing runs as
the cursor stages rows. Reuse the normal fixed comparison admission,
including the argument domain, short TEXT condition and NULL outcome.
On a hit, read the checked typed index path in the same epoch, resolve
the returned identity through the live runs, and compare the admitted
source cell with the argument before using its encounter ordinal.
A miss checks the staged keys for an omitted live row. Computation
settles the ordinary prefix or miss work at the same point as the resident
lookup. A dense identity span requires constant metadata. The first gap
opens two monotone run directories for starting encounter ordinals and
starting identities normalized to the first live identity. Each new gap
seals both coordinates before staging the next source row. With `G` gaps,
the directories retain a fixed cached prefix and windows, use `O(G)` scratch
bytes, and resolve a hit in `O(log(G + 1))` checked coordinate reads. The
lookup checks the next run's ordinal before accepting any inferred identity
in the preceding run. The point costs also include the checked index path and
a staged record fault. Miss verification can read all staged keys.
Consolidated inputs keep their existing monotone witness and ordinary
predicate rules.

### Reuse of complete ordered windows

An eligible independent derived range may borrow a completed
[monotone scalar window witness](v3-paged-ordered-and-aggregate-select.md#complete-monotone-window-witness)
from the file owner's bounded scalar cache. It must refer to the identical
registered epoch and table, with a matching key ordinal and schema. The
bound schema of the ordinary named operand supplies its table identity.
The child interval must be contained by the parent interval, including
the inclusive or exclusive endpoint rules. Every child projection must
name a retained parent column. A witness has complete ascending output
and no offset or fetch. The parent key appears in the retained projection.
Private overlays and already staged sources keep their ordinary route.

| State and guard | Action | Outcome |
| --- | --- | --- |
| The ordinary independent signed BIGINT primary range admits the shape and the bound source is eligible | Compare exact native ownership, table identity, endpoint containment and projected ordinals against the retained witness. | Same verified live sequence, or ordinary independent-range execution. |
| The checked parent supplies every covered key and projected cell | Resolve the child's lower and upper positions in the retained sorted rows. Settle the ordinary independent range predicate and projection work from the verified live count and exact matching count. | A complete admitted result extent, or ordinary evaluation if the work admission declines. |
| Transfer | Emit fresh owned rows in increasing key and encounter order. Use the existing private destination and result admission. | The original independent SELECT result, including repeated projection columns under their freshly bound labels. |
| Expired, incompatible or incomplete witness | Use the original cursor, projection scan and fallback. | Preserve source, result and error admission under the ordinary path. |

The completed parent has validated every live locator and all reached row
and column values under the same retained file owner. The proof covers
the original strict encounter-key and consolidated-prefix conditions of
the independent range. Current source binding and argument checking still
precede reuse. Reusing these immutable checked values avoids re-reading
them while the owner is live. Work admission uses the same direct
range computation, including its refusal and subsequent fallback.

With at most K retained rows and C cached columns, locating the child
interval takes O(log(K + 1)) comparisons. Binding a child projection of
width W uses O(CW) comparisons and fixed bounded mapping storage. The
result with M matching rows incurs O(MW) copies and ordinary output extent
admission. An attempted reuse adds bounded work across four entries before
the ordinary O(NC) full-source path. The cache retains no additional
payload beyond its existing limit.

<a name="same-interval-reuse-after-a-cold-row-record-operand"></a>

### Same-interval reuse after a cold dense operand

The independent signed BIGINT NOT NULL unary primary range can retain
all source lanes of its matching rows while proving encounter order in
one ordinary checked traversal. Admit an inline row source or an originally all-lane consolidated source
within the inline row codec width, a nonempty signed interval of at most
128 keys, at most 256 source and requested projection columns and a
maximum matching-cell extent within the existing 64 KiB cache limit.
The query source must have its exact registered native epoch owner. It
has already passed ordinary binding, predicate and projection admission.

The existing projected inline row decoder checks the complete carrier,
byte budget and every BIGINT tag even when its output projection is
one lane. Every signed payload bit pattern is a legal value. A declined
inline decode reaches the ordinary complete row decoder. A selective
dense range therefore checks the identical rows and diagnostics in
encounter order while decoding all lanes only for matching rows.
Retaining those matched lanes requires no additional page read or
data-dependent cell check. A consolidated input can use the complete selective dense reader when the
ordinary demanded lane set contains the whole schema. Otherwise it retains
its original requested-lane scan and first error because an unrequested
column block could carry an independent fault.

| State and guard | Action | Outcome |
| --- | --- | --- |
| First demand, admitted row-record shape and bounded key interval | Reserve the existing cache's bounded matching-cell storage and source ordinal map privately. Traverse with the checked narrow dense reader. Verify strictly increasing encounter keys across all live records and append the current projection to its original private candidate stage. | A provisional witness with every matched source lane. Allocation failure before the scan retains the original projected strategy. |
| Reached read error or encounter inversion | Report the ordinary reached error, or on an inversion discard the provisional witness into the ordinary independent-range fallback. | No logical work debit or retained proof from the incomplete scan. |
| Complete source and result | Charge the original direct independent range work using the exact live and selected counts and the current requested projection width. Transfer that projection in its bound ordinal order and retain the complete matched source lanes only after the output succeeds. | A complete proof for this epoch and exact interval, with the original result ownership and charges. |
| Later independent operand with the same checked owner, canonical table and signed interval | If all requested ordinals are retained, charge the original independent range work and transfer those cells in the requested order, including repeated ordinals. | Exact independent result without revisiting the source. Otherwise retain the ordinary route. |

The same projection-coverage rule can reuse a completed ordinary projected
range when it already contains every subsequently requested lane. It also
requires the exact native epoch owner, canonical table and bound interval.
No new columns are assumed checked on a consolidated source.

A checked construction or completed lane-qualified range observation can use
the fresh cursor already bound for the named operand. The independent direct
range reader borrows that exact owner and uses its own private read
allowance without advancing the ordinary cursor. A declined direct attempt
still creates the ordinary independent projected cursor at its original
position. When the complete selected-row owner and the direct window's
work, row and cell admission succeed, transfer each bound projection into
the destination stage once, copying only the checked source lanes needed
for the existing optional range cache. The temporary duplicate projected
row stage is unnecessary. The source rows and cache preparation remain
private until the checked transfer begins. For M selected rows and W demanded lanes, the checked private native
rectangle owns O(MW) cells and transfers that allocation into the retained
range; there is no intermediate owning row allocation. A fully checked
inline row source may keep additional lanes within the existing bounded
cache for cross-projection reuse. A declined
read or admission consumes no SQL work and exposes no destination row.

A short independent operand can also use the
[dense native construction witness](v3-paged-ordered-and-aggregate-select.md#dense-native-construction-witness)
when an acknowledged full-table construction or a completed native dense
range observation has checked the exact demanded lanes under the required
bounds.
Admit the original independent monotone range's row and projection work
before attempting direct selected reads. An admitted direct scan seeks
the first directory coordinate once, advances through the checked
contiguous locators and verifies the selected rows in encounter order. The usual
candidate owner receives only the requested projection and the bounded
range cache can retain all checked selected cells for the other operand.
For consolidated sources the direct route requires the exact construction
or an observation covering all demanded lanes, and reads only those lanes.
A fresh reopened consolidated owner first performs the checked requested-lane
scan or the admitted all-lane selective dense scan. For a short admitted
interval, the projected typed reader verifies each demanded raw tile in
original ordinal order and exposes the checked key on every row; only
selected lanes are copied into a bounded native rectangle. The inline row
route checks all original tags and record extents. The collector checks
strict encounter-key order before adding a match, so the normalized interval
bounds its exact retained row count even before the existing SQL work charge.
It transfers the completed rectangle through the same independent-range
replay, without a duplicate owning candidate stage. An inversion or region
admission decline destroys the private rectangle and retains ordinary
fallback; a reached ordinary checked error still rejects the statement.
Larger ranges and narrow shapes without a cache admission use the
sequential projected candidate transfer below. A clean completed scan
can retain the contiguous extent and checked lane mask for different future
intervals on that exact binding. Failed direct
speculation is discarded before that ordinary scan or its row-record
counterpart. The added direct cost is bounded by the same 128-key extent.
The direct route uses the window's cost admission, including its qualified
minimum source extent and maximum selected fraction. A shorter source or
denser selected interval retains the original sequential projected scan.
The logical work and candidate admission do not depend on this physical
cost choice.

For N reached rows, C source columns, M selected rows and W requested
projections, the row-record route checks O(NC) tags, decodes at most
N + MC values and copies O(MC) checked cache cells and O(MW) output
cells. The bounded cache stores at most 8192 signed values per entry,
independent of source cardinality. A later exact interval requires
O(CW + MW) ordinal comparisons and output copies, with no source
data-page I/O. Failed speculation on an encounter inversion adds at
most one ordinary prefix scan before the existing fallback. The weak
owner does not pin an epoch and a changed owner is a miss.

### Transfer one completed broad projected owner [I]

The independent derived operand already owns an empty indexed destination
with its exact bound result width. It can prepare its selected bag directly
using the same row representation and shared statement admission. This
suppresses the separate generic stage and final copying traversal. The
optional narrow signed interval/cache proof still uses its existing path.
For larger finite intervals, a prepared native selective scan of a unary
nonnullable BIGINT primary range and a checked source schema of at most
32 nonnullable BIGINT lanes visits every live locator in encounter order.
The normalized endpoints are signed and inclusive. Their distance does
not authorize a proportional allocation or direct seek. The 128-key cap
still governs bounded materialized range witnesses and direct rereads.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Independent projected operand, ordinary range binding succeeded and no cached/direct result produced | Prepare the original independent cursor and private candidate with the same destination width, byte and row limit, residency authority and indexed dense/generic representation. Bind output lanes once in projection order. | Destination stays empty and unborrowed. No source result has been emitted. |
| Native projected lanes admitted and endpoints normalize to a nonempty signed interval | Use the checked projected dense reader, now supporting any normalized interval for sequential visitation. On every reached row check the original inline record and full admission, or the requested segment blocks in schema order and their locator witness. Only selected native lanes are necessary after comparing the key. | All reached key and selected cell values agree with the ordinary projected decoder. The original complete physical page, row, cell and byte debits and first reached source error remain authoritative. |
| Wider source or empty/reversed/excluded-extreme interval | Keep the ordinary boxed projected reader; use the same key and encounter checks. | No relaxed column, endpoint, or corruption admission. |
| Each reached key | Check increasing encounter keys and original consolidated prefix eligibility before the next selected row. Admit the original output row/cell cap before appending the exact selected projection. For dense destination write one signed span; generic destinations use the ordinary owning row. | Complete admitted candidate prefix in original encounter and requested projection order (including repeated lanes). No pointer to a cursor buffer escapes that step. |
| Inversion, mixed placement or candidate exceeds its cap | Discard the private candidate, leave the original empty destination and ordinary source cursor intact, and use the original fallback. | No SQL work charge, destination row or new result witness from the abandoned attempt. |
| Cursor completes, exact row count and work/window admission succeeds | Settle the original independent-range debit using the same live and selected counts. Optionally collect the existing bounded range witness from the candidate when its complete payload fits. Move the entire checked candidate into the independent operand's empty optional owner before any caller borrows it. | One complete immutable owning relation with its original resident lease or paged scratch, no duplicate payload transfer. The ordinary matcher and output limits continue unchanged. |
| Source / private transfer fails, or destination retires | Reject with its reached failure and release the candidate and statement lease; on success retire the moved owner after its complete dependent demand. | No leaked reservation, retained partial result or database mutation. |

The selective reader's demanded raw segment tiles retain their original
validation before selection; unrequested consolidated lanes remain outside
its authority. The ordinary inline codec still checks all source tags even
on an excluded row. Extending the normalized range's comparison domain does
not change either format's byte coverage, bound lane mask, or retained
observation's required exact owner. The broad sequential reader can leave
a bounded contiguous order proof as before. Matched cells populate the
existing range cache only when their actual count and width fit its
independent fixed limits. Independent source/candidate speculation is unchanged when
work admission fails. Private physical transfer failures reflect the reached
owner operations; omitted duplicate frame reads/writes can disappear, and
no original source or logical SQL diagnostic is deferred past matching.

For N live rows, C source columns, M matches, W output lanes, R admitted
row limit, and P dense cells per private page, sequential visitation costs
O(NC) checked source work (inline tags or requested segment tile validation),
plus O(MW) selected-lane copies. Binding distinct/source output ordinals
costs O(W log(W+1) + W log(C+1)); schema width is independently bounded.
The exact candidate retains at most min(M,R) rows within the original
cell and byte limits, one existing 128 KiB stage lease and fixed transfer
windows; temporary native projections own O(C+W) cells. A dense spilled
candidate writes O(ceil(MW/P)) private pages plus the page headers, under
its existing cell extent and row allowance. Generic spilled rows retain
the ordinary checked framed payload and ordinal directory. No second
O(MW) row transfer or proportional scratch allocation occurs after a
successful scan. The optional matched-cell witness retains at most 128
rows and 8192 values. A failed speculative attempt adds at most one
original bounded prefix scan/stage before ordinary fallback. The destination
adoption is a nonthrowing owner move, with no row borrow before settlement.

Require native regression against the ordinary memory/boxed matcher with
broad and short intervals, repeated and reordered lanes, signed extremes,
empty/reversed intervals, mixed placement and encounter inversion. Compare
full typed and boxed cursor outputs, exact page/row/byte debit and first
reached error on independently damaged carrier and limited prefixes. Exercise
zero, partial and full shared credit, spilled candidate ownership, query
result lifetime and rejection before outer projection. Retain the same
paired broad JOIN measurement with cold/warm, delta/consolidated, narrow
and direct-ordering controls, exact emitted cells and attributed writes/RSS.

The [native broad owner campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/join-pipeline-results.md)
retains 180 exact observations and 84 independently reproduced summary
rows against the preceding qualified source. At 100,000 rows the broad
six-lane derived JOIN first-call medians fall from 89.481792 to 48.082917 ms
in delta and 90.702750 to 53.904458 ms in consolidated placement. The warm
medians fall from 83.103000 to 45.245917 ms and 91.368583 to 50.528708 ms,
with paired ratios 0.545520 and 0.554241. The matched reference warm
median is 30.430041 ms. Both layouts reduce eight-call attributed scratch
writes from 105.3125 to 49.09375 MiB. Peak RSS falls from 18.515625 to
17.984375 MiB in delta and 18.718750 to 18.328125 MiB in consolidated
placement, versus 20.390625 MiB for the reference. At 10,000 rows the
warm paired ratios are 0.527185 and 0.554342; attributed writes drop
from 10.28125 to 4.9375 MiB. At 1,000 rows they are 0.250588 and 0.297781,
with attributed scratch writes 0.5 to zero MiB. The delta warm median is
0.275500 ms versus 0.305459 ms for the reference.

The 1k/10k/100k narrow derived JOIN, two-lane projected JOIN and independent
ordered projection controls retain cold/warm paired latency ratios within
0.951786–1.065284. The largest increase is the 1,000-row delta full
narrow warm median 37.666 to 41.125 µs. Reopen is measured separately.
The 1,000-row delta broad reopen changes 0.282458 to 0.316792 ms and
100,000-row consolidated broad reopen 0.327292 to 0.372375 ms, with paired
ratios 1.122445 and 1.138638. These observations document the small
control variations as well as the measured broad improvement. The
100,000-row full narrow first query remains 7.408916/10.872875 ms versus
0.091291 ms for the reference; this complete cold validation obligation
is independent of the broad intermediate owner. Broad output sorting,
remaining pair/source scratch, and general non-range or mixed-schema
projection pipelines remain to be refined.

Let `L` and `R` be live source counts, `J` the admitted JOIN rows and
`B` the total bytes in staged inputs and JOIN outputs. Durable source I/O
reads the checked cursors once per distinct table. For each stage,
sequential scratch staging writes `O(B + L + R + J)` bytes and has at most
that extent live on disk. A scratch
fault reads one bounded frame. Repeated random access requires one such
fault per reached ordinal after the latest cached row. For an indexed join
the existing right sort and left search use `O(R log R + L log R + J)`
key comparisons and encounters. Residual and product shapes can require
`O(LR)` candidate visits with the existing explicit SQL work and
intermediate limits. Include key comparison width, scratch frame transfer
and downstream SELECT costs separately. No SIMD or parallel speedup is
claimed for file faults.

The `paged_join_parity` native engine test compares cold file and memory
results through aliases and merged labels, NULL and duplicate keys, all
preservation modes, empty and self-joined operands, compact signed-key
ordering, grouped and windowed output, and a pinned snapshot after another
commit. It grows consolidated and delta-backed sources past the private
resident prefix. Nested cases cover derived ordering and DISTINCT, LATERAL
captures and NULL extension, scalar cardinality errors, deferred expression
evaluation, membership NULL rules, checked directory count followed by
payload demand and the first reached failure before an outer result window.

The [typed selective range qualification](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/join-pipeline-results.md)
records 180 exact observations and independent replay of 84 summary rows.
At 100,000 rows, the cold consolidated two-lane derived JOIN changes from
10.511875 ms to 9.391334 ms with paired ratio 0.909578. Its warm median is
64.000 µs, compared with 40.333 µs delta and 29.291 µs reference. The
six-lane narrow cold medians remain 7.465750 ms delta and 11.145209 ms
consolidated. Cold source acquisition retains the complete locator and
demanded data validation even when the interval returns 32 rows. Broad
100,000-row JOIN warm medians are 83.281375 ms delta and 90.566708 ms
consolidated against 30.398333 ms reference. Their peak RSS medians are
18.484375, 18.734375 and 20.421875 MiB respectively. The two native broad
paths retain 105.3125 MiB of attributed scratch writes over eight calls.
Further broad materialization and cold validation cost reductions remain
open under the same checked work and resource constraints.
