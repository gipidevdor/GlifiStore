# ADR 0071 — Defer the existing empty WAL file synchronization

Accepted on 2026-12-22 for GFS-STORAGE-001 and GFS-TX-001.

Opening an existing V3 main and an existing empty WAL still requires the
exclusive native owners, exact equal anchors, selected main extent, checked
RootSet boundary, Reserve credits and predecessor witness. Synchronize the
WAL's containing directory under the same namespace admission. The read
owner can then retain the checked generation without synchronizing an
already empty WAL descriptor.

Record a private pending synchronization obligation for that exact locked
WAL descriptor. The first otherwise admitted commit settles it before any
WAL resize or write, before arming, and before releasing the file read gate.
A successful synchronization clears the obligation. Failure leaves the
owner healthy, the WAL unmodified by the commit, and the obligation pending
for an ordinary retry. Discarding a read-only owner discards the obligation.
No creator, newly created sidecar, incomplete-WAL clear or complete redo
may defer its existing synchronization. All armed commit barriers and redo
authority remain unchanged.

Open now admits a checked read owner even if the deferred file
synchronization would fail. That failure occurs during the first admitted
write preparation as a definite rejection. Directory synchronization and
its failure remain at open, and disjoint or stale write admission still
precedes the deferred file action. The
[operational model](../spec/models/v3-file-foundation.md#existing-empty-wal-read-admission)
defines crash cuts, state, ordering, retry and qualification obligations.

[ADR 0075](0075-v3-alternating-durable-anchors.md) extends the admitted stable
anchor pair to the exact alternating predecessor and current descriptors.
The deferred synchronization obligation remains tied to the same locked
empty WAL and precedes arm in either publication mode.
