# ADR 0108 — Release proven unreachable physical file ranges

## Decision [I]

Add explicit native sparse-space maintenance under the existing exclusive V3
file owner and writer/read gate. Settle the durable checkpoints first, verify
both actual durable anchors and their typed content graphs independently, and
exclude their root and Reserve witnesses. Release only contiguous absent runs
through Darwin's checked `F_PUNCHHOLE`. Logical high-water, current and peer
catalogs, epochs, both anchor records and allocation authority stay coherent.
The result counts the submitted absent page addresses, with allocated-block
measurements retained separately. A failure during sparse deallocation or its
main sync reports the checked error and may leave already submitted absent
ranges sparse; committed logical state is unchanged and the operation is
retryable under a fresh independent census. The existing checkpoint failure
contract remains in force.

See the [operational model](../spec/models/v3-unreachable-space-release.md) for
the union proof, resource bounds, exact outcomes, owner and verification
obligations.

## Consequences

Consolidated tables can return now-unreachable predecessor row storage to the
filesystem once both pinned owners and durable anchor dependencies are clear.
The physical file allocation can decrease without rewriting the living column
segments, adding a new V3 encoding or altering page reference coordinates. The
existing durable Reserve transition remains the sole authority for reuse.
Generation-ordered persisted retirement, generalized reusable-range allocation
and logical extent compaction remain open. Measure physical allocated blocks,
logical bytes and maintenance latency separately on the admitted APFS target.

## Checkpoint scheduling refinement

Allow a positive generation interval to schedule the same checked sparse
operation after an explicitly requested checkpoint. The default is disabled.
The owner serializes the last successful census generation with the file.
The scheduling hint has no persistent authority. A blocked reader defers
maintenance after ordinary checkpoint success. Other maintenance failures
remain visible and may follow successful redo retirement. Automatic commit
retirement never incurs a census. See the operational model for retry,
reopen and amortization obligations.
