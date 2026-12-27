# ADR 0080 — Reuse the live reclamation census

Accepted for native qualification on 2026-12-22 for GFS-STORAGE-001,
GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.

Live maintenance already obtains an exhaustive, checked content census
before it selects the lowest absent physical addresses. While the same
exclusive native owner and serialized writer retain that checked catalog
generation, the exact selected address sequence proves nonintersection
with the base graph. Reuse that private synchronous proof during commit
admission after checking its actual owner, complete base descriptor and
RootSet and the exact reclaimed frame sequence. An unmatched proof uses
the existing independent graph walk.

The public raw commit entry points have no access to this proof. Recovery
continues to inspect the complete WAL and independently prove reclamation
against the checked base graph. The existing frame, credit, horizon,
root-boundary, durable-write, synchronization and recovery rules remain
in force. The proof does not survive the synchronous operation or appear
in any durable image. A physical reread formerly performed before live
arm is eliminated on the matched private route; failure of a subsequent
unperformed redundant read is outside that route's observable I/O events.

The [reclamation model](../spec/models/v3-page-reclamation.md#reuse-of-the-live-census)
defines the exact authority, transitions, bounds and qualification
obligations.
