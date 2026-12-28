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

After durable lane handoff, an execution-guarded caller with a finite
deadline or possible stop tries the existing shared file gate immediately.
If unavailable, use a caller-private stop-aware wait with an exponentially
increasing retry interval capped at 1,024 microseconds and clipped to the
same absolute deadline. Native shared mutex admission has no interruptible
wait. This local cost avoids replacing the gate across file publication,
backup and maintenance or notifying readers on every ordinary writer exit.
No wait owns a file borrow or snapshot. Lane selection, FIFO handoff, default
gate acquisition and reacquisition of an already pinned scan retain their
existing protocols. A saturated wait can miss a short gate opening. The
retry cap is a scheduling parameter, not a bound on response time.

This adds two native error categories after the existing values. There is
no grammar, catalog, file or transaction format change. Qualification
requires deterministic interleavings and native concurrency verification.
