# ADR 0113 — Admit explicit checkpoint work by pending record count

Proposed for qualification under GFS-STORAGE-001 and GFS-TX-001.
Refines [ADR 0103](0103-v3-automatic-small-deferred-commit.md) and
[ADR 0097](0097-v3-installed-redo-retirement.md).

An application can choose a quiet point to pay acknowledged redo debt.
Unconditional checkpoints take the exclusive file gate and can also start
scheduled sparse release. A separate debt query would race a later writer.

Expose synchronous `checkpoint_if_needed(minimum_records)` under the
existing writer mutex. A positive threshold admits a complete prefix or
one standalone installed record by count. A decline returns false before
requesting the reader gate. On admission, take the gate in ordinary order,
run mandatory settlement and return true only on success. A zero threshold
is invalid. The [operational model](../spec/models/v3-conditional-checkpoint.md)
defines retry obligations and the independent empty-sidecar binding.

Expose `try_checkpoint_if_needed(minimum_records)` as the same operation
with a single immediate attempt at each required lock, writer first. Report
`busy` when either acquisition fails, including a spurious failure. The
caller controls any retry and must allow for a different count on each call.
Only an observed count below threshold
can return false, including the zero debt of memory databases. The try form
does not advertise writer demand or wait for a reader to yield. Admission
still leads to synchronous storage work with the same retry and poison rules.

Keep the original checkpoint, sparse release scheduling, SQL snapshots,
commit acknowledgement, log format and recovery. No background ownership or
configuration changes are needed. A threshold above the retained cap can
always decline once writer ownership is acquired. The blocking form may
wait, and an admitted request can encounter
the full cost of synchronous home installation. Reverting callers to the
unconditional API requires no file conversion.

## Limit exclusive access to home installation

The admitted conditional calls retain sole writer ownership through the
final WAL barrier. Keep the exclusive file gate for every required home
anchor write and synchronization. Once the installed home is durable,
release the gate before truncating and synchronizing the WAL. Snapshot
readers use immutable main pages and never consult the writer's sidecar
or debt counters. Failure here cannot arm another publication or change
source health. Keep the full pending count until the final barrier succeeds.

This removes the WAL retirement wait from reader exclusion while preserving
the same writer occupancy, lock admission, barrier order and retry rules.
Keep ordinary checkpoint, backup and mandatory pre-commit retirement on
their existing exclusive path because they may perform further gated work.

Review the public engine boundary and the shared native retirement fault
witnesses against the model before qualification. Reader overlap and tail
latency need separate native evidence.
