# Bounded multigeneration V3 redo and checkpoint [P]

- Proposed refinement of `GFS-TX-001`, `GFS-STORAGE-001` and
  `GFS-FINAL-PAGED-HTAP-001`.
- Composition [file foundation](v3-file-foundation.md), [root epochs](v3-root-epochs.md),
  [alternating anchors](v3-alternating-durable-anchors.md),
  [reclamation](v3-page-reclamation.md), and [final paged HTAP](final-paged-htap.md).

This proposal changes acknowledgement and recovery boundaries. It requires
an ADR, an admitted V3 wire refinement and executable transition witnesses
before it can govern production. The existing implemented commit installs
one complete redo transaction, synchronizes home pages and anchors,
retires the WAL and then publishes its target. That contract remains the
authority for the ordinary profile. The implemented
[retained redo prefix](v3-retained-redo-prefix.md) amortizes retirement
after fully synchronized home publication. The [bounded exact-hit group commit](v3-bounded-group-commit.md) refinement
can combine overlapping disjoint row replacements into a single installed
physical generation. The [metadata-only COW intent](v3-cow-intent.md) can
transfer that complete fresh target without full-image redo. The implemented
[deferred home checkpoint](v3-deferred-home-checkpoint.md) admits a bounded
fresh complete-redo chain, acknowledgement after WAL synchronization and
home transfer, and a later main barrier. It validates and replays all
admitted complete records before retirement. Acknowledgement
from WAL before home installation and general multigeneration group
membership remain separate proposed transitions here.

## Authority and state

One writer sequencer orders logical transactions, verifies each dependency
against its actual predecessor, assigns physical identities and prepares
immutable after-images. For a checkpoint at generation c, the deferred
profile owns a consecutive sequence of complete admitted transaction
records from c+1 through generation d and at most one private unsealed
group. Each record binds the exact base and target RootSet and ordered
qualified frames. A bounded group seal binds the same file identity,
generation interval, record count, encoded extent and ordered checksum.
It has an explicit discriminant and checked lengths. All complete groups
are synchronized before acknowledgement.

Later group members bind through a qualified, private predecessor resolver
including every earlier prepared member's immutable frame owner, catalog
metadata and exact accounting extent. They do not all prepare against the
same published root. A rejected member advances neither its predecessor nor
the physical allocation sequence. Keep the existing table dependency
conflict model in the initial group profile. The current sparse publication
requires the exact latest descriptor and owner. The private resolver must
provide the same checked authority before any later group member can use it.
Finer row/key/range conflicts and separation of logical revisions from
physical placement require their own rebase and absence/phantom proofs.

The first refinement admits tail-only physical allocations while a deferred
prefix remains outstanding. The existing Reserve and retirement transitions
continue under the ordinary profile after draining that prefix. This limits
the initial proof to disjoint fresh destinations and one checkpoint owner.
The outstanding record sequence preserves the exact base credit set. It
may neither create nor consume Reserve addresses, recycle a predecessor
RootSet nor certify reclamation. Every successor covers its complete new
physical tail and carries the exact preceding anchor, including mode and
high-water mark.
Admission counts logical frame bytes as well as physically stored bytes,
group participants, outstanding generations and retained index coordinates.
Caps must derive from the existing file and WAL extent limits and declared
memory/ownership bounds. At capacity the sequencer may checkpoint, wait for
acknowledged progress or return the existing bounded resource diagnostic
before arming a new group. No unbounded queue or retry is admitted.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy sequencer, exact published root and admitted group capacity | Validate each candidate against the preceding prepared generation, retaining original statement and conflict outcomes. Stage frames and the publication owners before entering the armed phase. | Ordered complete private group or definite rejection. |
| Prepared group | Append ordered records and a complete seal into the one WAL. Require checked canonical geometry and checksums for every member. | No newly visible root. Any armed I/O failure is indeterminate under the group contract. |
| Complete seal synchronized by the native full-sync authority | Publish the exact immutable generation sequence or the final root with ordered transaction acknowledgements under the sequencer. An acknowledgement requires the complete durable group. | Readable committed generations whose pages may reside in WAL, with no home installation prerequisite. |
| Reader admitted to a registered generation | Resolve every qualified reference through the exact retained main or WAL owner. Hold the owner through each checked positional read and until its last borrow completes. | Same qualified bytes, row visibility, limits and first reached corruption or I/O error. |
| Checkpoint admitted at a complete durable generation | Resolve its required after-images, install them in checked address order and synchronize the main anchor. Older retained owners and all redo dependencies remain protected. | Durable home prefix. Checkpoint does not change the logical contents of an acknowledged generation. |
| Entire WAL prefix installed and synchronized, no retained reader or in-flight borrow names its bytes | Reset the physical log through the checked retirement transition. | Reclaim log capacity. No acknowledged root depends on retired bytes. |
| Crash or terminal armed failure | Validate the actual anchor pair and the consecutive complete sealed WAL prefix, including all checked frame and root transitions. A short unsealed suffix has no publication authority. A malformed complete record is rejected under the ordinary corruption rules. Replay the complete prefix before retirement. | Exact recoverable committed prefix, or preservation of rejected files. |

An initial implementation can reset the log only after the entire prefix
is installed and all WAL readers have left. Incremental physical log
rotation requires its own segment-reuse and atomic extent protocol. The
checkpoint horizon and the page-reuse horizon include the two durable
anchors, retained snapshots, in-flight page reads and every outstanding
WAL dependency. Reclamation cannot infer safety solely from a newer root.

A checkpoint may advance more than one generation. An alternating slot
selected by target parity alone could overwrite the only latest valid base
anchor when the generation difference is even. The first proposed deferred
checkpoint installs all complete tail images, writes the target to the slot
opposite the current durable base and fully synchronizes it, then mirrors
the target into the second slot and fully synchronizes again. During that
transition recovery can admit a nonadjacent anchor pair only when the
complete sealed WAL chain binds both exact anchors. WAL retirement requires
the stable complete target pair. The observed extent during this transition
must be within the checked base and target extents.

When acknowledgement depends on WAL alone, external truncation of a
previously acknowledged suffix can be indistinguishable from an interrupted
unacknowledged append. Qualification must define the threat boundary for
the exclusive native owner and reliable full synchronization. If detection
of arbitrary post-acknowledgement WAL truncation is required, the format
needs an independently durable acknowledgement frontier with its own
ordered synchronization and recovery proof. A successful seal append alone
cannot supply that frontier.

## Generation-indexed page resolution

For `PageRef(id,birth)`, the birth identifies its exact transaction record.
An immutable generation directory records each admitted transaction's
anchor interval, stored record offset, frame geometry and bounded compact
offsets. The existing contiguous tail invariant resolves an in-record
destination ordinal arithmetically. It therefore needs no hash node per
fresh page. A later old-address profile can add the existing bounded
verified sorted old-frame prefix and the exact retirement proof. A reached
frame is still checked against its complete envelope, identity, birth, role
and checksum before providing a view. A missing in-generation frame or an
extent mismatch is an error at the ordinary requested reference.

Directory entries are immutable after the complete group becomes visible.
The directory may use bounded resident metadata for a short prefix and a
paged derived index for larger admitted prefixes. The derived index is
rebuildable from the checked WAL and carries no independent commit or
allocation authority. A reader must choose its access owner before taking
a native byte borrow. The checkpointer may install a fresh extent while WAL
readers retain the same pages. Departure from the tail-only mode requires
an additional proof that no visible reader observes an overwritten
incarnation or a partially transferred image.

For G outstanding generations, F frames, B page bytes and C bounded old
coordinates per future record, generation lookup costs O(log(G+1)), with
O(1) checked tail ordinal derivation or O(log(C+1)) checked old-coordinate
lookup. Directory metadata is O(G(1+C)) in the general profile and O(G)
for full-framed tail-only records. Compact framing retains at most its
admitted bounded offsets per record. Large directory residency and its
rebuild I/O require explicit pages and caps. Verification and checkpoint
each inspect O(F·B) bytes in ordered bounded windows. Group publication
requires one full WAL synchronization per admitted group, while home
installation and log retirement retain their required full-sync barriers.
The maximum acknowledged state, backlog size, oldest snapshot lifetime
and output-dependent SQL work remain distinct bounds.

## Verification obligations

Model ordered group membership, read-your-writes, competing conflicts and
limit failures, withheld acknowledgements, full and partial record writes,
group seal cuts, every native synchronization outcome, concurrent
checkpoint and reads, pinned generations, missing and malformed frame
coordinates, exact page-owner transitions, log exhaustion and reopen.
Recovery must never silently discard an acknowledged complete record.
Compare synchronous acknowledgement latency, final checkpoint completion,
throughput, RSS, file extent, and process-attributed writes to the actual
preceding source under the same durability settings. Grouping independent
writers can amortize synchronization when commits overlap. A single writer
and a forced final checkpoint remain separate control workloads.
