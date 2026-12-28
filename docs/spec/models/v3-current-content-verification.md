# V3 current content verification

This read-only refinement of [page reclamation](v3-page-reclamation.md)
uses the same checked graph without selecting, authorizing or reclaiming
a single address. It supplies the physical portion of a current database
integrity check. The logical catalog verifier still has to check every live
row against the key relation, including an omitted primary entry.

## Authority and transitions

The caller keeps sole writer authority from admission through the final
logical check. The owner, published boundary and page roles cannot change
during the operation. Old epochs and page pins confer no write authority.
A deferred anchor can lag the acknowledged owner. Its installed main-file
images are authoritative for this inspection under the existing file lock.

1. Acquire the healthy owner's anchor. Propagate its first failure. Generation
   zero has an empty reachable graph and succeeds immediately.
2. Reject allocation ledgers as unsupported and a high-water mark beyond
   the maintenance bound as a limit. Read the current RootSet and immediately
   named roles from the main file. Require equality with the owned boundary.
3. Check each current credit's canonical Reserve image, then the previous
   RootSet witness under its admitted incarnation. Previously spent credits
   can now hold ordinary current content. Never revalidate their preimages.
4. After the boundary succeeds the SQL caller releases the exclusive file
   gate, retaining the writer. A direct caller keeps its original authority.
   Inspect the current catalog graph through ordinary uncached typed reads.
   Each reached reference must fit the current identity, incarnation, page
   role and bounds, excluding the current root and protected credits.
   Propagate the first failure including I/O, corruption and read limits.
   An absent catalog has no content edges. Allocation failure returns limit.

The physical walk alone conveys no authority for future reads or writes.
It leaves the generation, caches, redo obligations and page ownership unchanged.
Unreachable stale bytes or sparse holes are legal. Historical graphs, anchor
selection, replay and device durability are outside this inspection.

## Bounds and verification

For C current credits and R reached content references the work and I/O
are O(1 + C + R) page visits including repeats. The maintenance high-water
and read caps and the RootSet credit cap apply before exceeding their
respective budgets. Scratch is bounded by the ordinary graph walk's tree
heights, checked page buffers and bounded value decoding. No census bitmap
or persistent witness survives. Check empty, deferred and reused roots,
malformed reachable pages, injected read failure, and a valid graph with an
omitted live key rejected by the subsequent logical check.

## SQL owner guard and independent semantic pass [I]

The public check rejects moved and poisoned handles before reaching the
file. Memory owners report unsupported. Admit a single physical generation
under the ordinary writer authority and exclusive file gate. Recheck health
after acquiring them. Follow physical acceptance with the ordinary complete
catalog recovery and validation from the same file, using private ownership.
A valid envelope alone cannot establish total index coverage. Uncommitted
edits stay private. Abandon the temporary catalog on either outcome without
publishing a generation. Only a completed check can seed the guarded
current-owner admissions below. This includes
all logical limits and allocation failures of full recovery. Materialized
catalog memory may grow to the recovery cap in addition to the earlier
physical verifier's scratch. No comparison assumes the index is authoritative
before its correspondence to live values is checked.

A [verified backup](v3-verified-backup.md) also executes this admission
before its mandatory checkpoint, under the same uninterrupted authority.
Discard the materialization before transfer. Indeterminate checkpoint I/O
quarantines the source under the existing contract. If publication of the
private copy alone is uncertain, check the source owner's health separately.
A result cannot certify physical power-loss behavior, inactive WAL media,
unreachable history or an externally modified, live file. Verify steady
and deferred generations, a held older reader, allocation rejection and
ordinary lazy reads of files that fail the whole-graph check.

## Reader overlap and exclusive publication [I]

Before lending the gate, capture only the optional pair census handle.
The first lane links it at open. During both walks keep this handle opaque.
The physical walk passes no reachability cache. Logical recovery uses
current positional page and row readers with private checked scratch, never
a lane cursor, point frame, absence ring or shared accounting. Readers may
populate their own caches, retain epochs and edit private files. A second
writer, quarantine, checkpoint, reclamation and publication all require the
same writer mutex, so no home byte, current epoch or health decision can
change. Generation zero skips the physical walk and keeps the original gate.

On the first physical or logical failure drop private scratch and return
without publication or settlement. Preserve the order of boundary, graph,
catalog, canonical validation and owner checks. On success discard recovered
rows and retain only the exact epoch, optional accounting and sorted proofs.
Advertise ordinary writer demand while reacquiring the exclusive gate. Check
health and the same published owner before replacing proof or accounting
state. On mismatch discard both. No reader waits on a writer while holding
the gate for this handoff. Backup then enters the existing settlement phase.

The writer still covers every read and the full recovery cost. Exclusive
work covers boundary checks, O(T) replacement and any subsequent settlement.
One unlock and reacquisition add scheduler-dependent wait, no page reads,
rescans or new allocations. Existing concurrent reader bounds apply in
addition to audit scratch. Pause a directory read in each walk. Require a
reader to see the committed row, a conditional writer to report busy and
the original first error on a failed second walk. Verify no target appears
on rejection, then retry and reopen. Keep the initial boundary contention
test and the post-settlement transfer test.

## Derived admission after explicit audit [I]

Require the same serialized writer throughout both walks and the exclusive
file gate for publication. Reopening begins with no evidence. Mere directory
traversal, opening metadata or a failed check grants nothing. Stage two
independent facts during ordinary logical reconstruction. Accept an optional
bounded accounting vector only if all table header measurements, per-table
logical recovery row byte differences and cumulative cells fit and the total
agrees with final canonical validation. Decline this vector on an unindexed
composite relation, an inconsistent charge, a table outside the ordinary
accounting shape or checked pages beyond the current catalog read cap.
A table's directory count flag is the ordinary checked physical count.
Retain only a complete vector at its exact file anchor. This authorizes
accounting only. The first current keyless admission can consume the vector
through its usual guard. Changing file owner or generation revokes admission
except for the [maintenance-only transition](v3-catalog-census-reuse.md).

Separately stage up to the SQL table limit of 128 exact BIGINT pair relations. Require a live
index of the exact bound ordinals, row-only dense nonnullable schema,
no segment, no tombstones, complete inline fixed-value admission for every
record, and live count equal to the RowId high-water mark. The ordinary
recovery walk has checked strict index order, exact two-coordinate tuple
and RowId against the independently recovered row for every entry, and equal
cardinality. Two different admitted index keys cannot name the same live
RowId, so the resulting injection is surjective. No proposed tag, persisted
cardinality or supplied extent alone can imply this fact. Publish only after
the full SQL catalog including all other tables validates. Retain weak
registered owner and exact descriptor under shared native lane authority.
No synthetic row, operation-specific admission or writer construction
follows from this observation.

For read admission on a terminal typed point miss, after the current ordinary index traversal,
admit that relation on the exact epoch object and control block, width and
descriptor. Use the same conservative three reads per row, byte and visit
guards as the checked pair publication. A tighter allowance, prior cursor
work, different generation or optional cache decline preserves the ordinary
locator check and first failure. Private mutation admission uses its own guard below.
Release all scratch when leaving the audit. Backup can reuse the
same verified source scan even if later target I/O fails. This proof cannot
move across a reopen, an independent copy or normal SQL publication.
Only the narrowly proved credit-only transfer in the
[pair model](v3-pair-index-refinement.md) applies to all qualified relations.

Additional accounting costs O(T + S) time and O(T) retained words for T
tables and S schema bytes. Row-shape bookkeeping is O(1) per visited row.
Collect exact descriptors in a private bounded vector only on the first
eligible relation. Allocation decline disables this optional publication.
After the final owner and catalog check, sort by table identity and move
the whole vector into the shared owner under the exclusive gate. Never
publish a partial failed audit. An older reader with a different epoch
cannot access these proofs. The previous and candidate vectors each hold
at most T <= 128 descriptors. Sorting costs O(T log T) and lookup O(log(T+1))
with one exact comparison. Destruction and replacement cost O(T).
The independent four-slot directory gap ring retains its original bound.

The relation check adds O(log(T+1)) work and no reads per qualified miss
after the checked typed descent. Qualification itself remains a full audit,
outside the query timer. Fault an authority-only page after a successful
audit, require a negative answer without a directory walk, retain ordinary
hits and prove invalidation on a changed owner. Check the first unkeyed
append without a redundant census. A malformed omitted live key rejects
the audit before any new authority can escape.

## Exact predecessor admission for one private pair edit [I]

Logical recovery above establishes the same complete relation required
by the [single-pair refinement](v3-pair-publication-witness.md). A cursor
bound to that exact owner, full descriptor, admitted ordinals, complete
width and nonzero count can offer this separately checked relation at the
two ordinary predecessor guards in private staging. It cannot claim writer
construction, install a prepared operation, relax its resource bounds or
skip the SQL decision. Retain the complete catalog footprint, ordinary work
and current schema checks. Resolve the original index, locator, record key,
identity and version again. The existing private point evaluator and checked
ordinary publication retain successor uniqueness, key conflict, conflict
rebase, retained generation, checked I/O and first-failure authority. Only
after preparing one exact private transformation can the ordinary mutation
witness be installed. The check is constant space and work in addition to
the admitted path and target checks. Failed or unsupported admission returns
to the existing ordinary staging path. Verify a point update and rollback
under the audited view and a changed generation containing a new live key.
