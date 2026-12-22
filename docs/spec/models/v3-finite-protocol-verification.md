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
