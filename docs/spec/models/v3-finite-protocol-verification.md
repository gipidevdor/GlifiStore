# Finite V3 commit and reclamation verification

- Requirements `GFS-TX-001`, `GFS-STORAGE-001`, `GFS-FINAL-PAGED-HTAP-001`.
- Composition [file foundation](v3-file-foundation.md),
  [alternating anchors](v3-alternating-durable-anchors.md),
  [page reclamation](v3-page-reclamation.md), and
  [reader epochs](v3-root-epochs.md).

The independent executable finite model explores a bounded abstract state
space for the existing serialized V3 protocol: four content addresses,
two registered reader epochs, one Reserve credit, at most five generations,
one pending transaction, alternating durable anchors and the seven guarded
commit stages. The root contains one content reference and optionally a
Reserve address. Every modeled content cell includes identity, birth and
logical value. The model omits root-page coordinates, checksums, byte
transfer, tree edges and external raw-page pins. It admits only a
single-cell mutation or reclamation, so exclusion from the active root
is an exact reachability proof in this finite graph.

| State and guard | Transition and invariant |
| --- | --- |
| Idle, generation below bound, tail or Reserve available | Prepare a mutation with a new content incarnation. Neither published root nor home bytes change. |
| Idle, no older retained reader, no credit, dead content address | Prepare a maintenance successor using that dead address as a Reserve. The base content remains unchanged. |
| Prepared | Reject without effects, or write a complete logical redo record. |
| WAL written | Synchronize the record. A crash before this boundary may retain the complete record or lose it. |
| WAL synchronized | Install the target after-image. The current published root remains the base. |
| Home written | Synchronize the new anchor and its content, retaining the preceding anchor. |
| Home synchronized | Retire the redo. A crash can either retain or omit the already installed record. |
| Retiring | Confirm retirement and publish the target. Durability acknowledgement advances only now. |
| Crash or interrupted I/O | Clear process-local reader ownership. Replay a complete redo and repair the anchor pair, or select the durable base if redo was lost before synchronization. The recovered generation is the durable base or the complete target. |
| Registered reader | Read only its exact retained content incarnation. Release may occur in any phase. New reader admission during transport is limited to a fresh-tail mutation and the current published root. |

The checker enumerates all reachable states and interleavings within the
bound, deduplicating full states. In each state it checks nonregressing
acknowledgements, exact published and retained-reader content, separation
of credits from live content, a single successor dependency, and consistent
confirmed/installed anchors. The check is over the modeled transitions,
including the alternative pre-sync and retirement crash outcomes. It is
independent of the C++ file implementation. Existing byte codecs,
recovery fixtures, live fault injection and native race tests establish
separate implementation observations. This bounded model is not a proof of
the production storage engine or physical power-loss behavior.

## Retained installed redo

A second finite checker models the optional
[retained redo prefix](v3-retained-redo-prefix.md) with a smaller bound of
three complete records and six generations. A generation represents a
complete and distinct logical state; byte geometry and page ownership remain
with the first model and the real file fixtures. A complete prefix consists
of consecutive installed generations ending at the durable home boundary.
There can be only one pending successor. Preparation cannot cross the
prefix capacity. An incomplete or unsynchronized append may disappear;
a complete append may survive and be replayed. A synchronized append must
survive. Home synchronization makes the target eligible for acknowledgement
without immediate retirement. A retirement failure owns a pending empty
synchronization and admits no later append until it is settled. A crash
during retirement may leave either the old installed prefix or an empty
sidecar, both resolving the same acknowledged home generation.

The checker enumerates all bounded states and transitions, checks
nonregression, consecutive installed records, the pending home/WAL order
and the acknowledgement boundary, and requires witnesses for a full-prefix
drain, recovery of an unacknowledged complete append and a retirement retry.

## Sealed fresh-tail intent

A third finite abstraction covers the [large fresh-tail intent](v3-tail-intent.md)
with one pending strictly next generation and at most six generations.
The original durable generation remains immutable while the prepared intent,
provisional tail and seal are written. Model incomplete prepared metadata,
partial and complete tail transfer, data synchronization, incomplete and
complete seals, seal synchronization, target-anchor transfer and
synchronization, and retirement. Recovery of an unsealed prefix truncates
only provisional tail data with its original stable base. A complete seal
can survive a crash before its own synchronization because the complete
home data already passed its synchronization. After seal synchronization,
roll-forward is required. After anchor synchronization and retirement, a
valid empty WAL also selects the target. No acknowledgement advances before
both the target anchor and retirement synchronization.

The checker explores the alternative modeled crash outcomes and verifies
monotone acknowledged and durable generations, seal authority after complete
data, and the absence of acknowledgement of a provisional tail. Actual
record framing, byte checks, interrupted repair and native fault tests
remain separate refinement obligations.

## Deferred home checkpoint

A fifth finite abstraction covers [deferred home checkpoints](v3-deferred-home-checkpoint.md).
The model bounds the prefix to three complete generations and the total
extent to six generations. Its synchronized redo, visible epoch, last
acknowledgement, synchronized home boundary, original base and two anchor
slots are separate coordinates. It explores incomplete and complete appends,
WAL synchronization, home transfer, acknowledgement, both checkpoint anchor
writes and barriers, and retryable retirement. An interrupted anchor write
can preserve its prior bytes, tear, or completely persist. A complete
unsynchronized append can survive or disappear. Recovery of the admitted
complete prefix resolves the same acknowledged generation or a later complete
successor. The checker verifies the bounded chain and a surviving exact anchor
through every modeled cut and requires witnesses for acknowledgement before
the home barrier, a full prefix and retirement. The actual compact wire,
short suffix, exact fresh page replay, checkpoint retries and snapshot
preservation are exercised separately by the native file and SQL fixtures.
