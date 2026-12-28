# ADR 0115 — Caller-directed withdrawal from reader admission

Adopt [bounded read withdrawal](../spec/models/bounded-read-withdrawal.md)
for the existing bounded reader requirements. A full reader set can impose unbounded waiting even when
the FIFO itself has a fixed capacity. A client timeout that abandons an
unjoined caller leaves a live request and its parameters behind.

Offer a synchronous opt-in SELECT admission with a stop token and an
absolute monotonic deadline. Queue nodes remain private stack objects.
Both neighbors are protected by the same admission mutex. A cancelled
holder returns its actual lease, never a speculative slot. Mutating
operations and transaction completion keep their original result rules.
Keep the original admission-only cutoff by default. Allow an explicit
execution check at the existing safe scan boundaries and before a successful
answer leaves the call. A completed step has no live file borrow across the
writer handoff. The reader retains the exact epoch until ordinary cleanup.
A cooperative stop is terminal even during speculative work. Synchronous I/O
and private operators can still delay completion.

This adds two native error categories after the existing values. There is
no grammar, catalog, file or transaction format change. Qualification
requires deterministic interleavings and native concurrency verification.
