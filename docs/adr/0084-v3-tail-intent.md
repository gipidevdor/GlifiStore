# ADR 0084 — Large fresh-tail intent with a separately synchronized commit seal

Accepted for optional native qualification on 2026-12-22 for
GFS-STORAGE-001, GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.
The implemented wire, storage and fault fixtures pass targeted isolated
native Release verification. Integrated qualification and native
comparative measurements govern adoption of the default.

For a large, checked, immutable contiguous fresh tail, duplicate full
after-image transfer to WAL and main may dominate durable publication.
Admit an optional V3 sidecar record that binds the exact base and target,
full logical frame count and ordered image checksum. Preserve the existing
ordinary logical WAL quota and all pre-arm checks. The first candidate
requires an alternating target, fresh final RootSet, only fresh ordered
destinations, empty Reserve credits and no allocator ledgers.

Synchronize the prepared intent, install and synchronize the actual complete
fresh tail, append and synchronize its separate commit seal, write and
synchronize the target parity anchor, and retire WAL with its existing
synchronization. This deliberately exchanges two additional full syncs for
eliminating the duplicate complete WAL image write and readback. A complete
seal retains roll-forward authority using the checked durable tail; an
unsealed intent authorizes truncation only of an admitted provisional tail
above an exact intact stable base. A malformed complete record or a sealed
intent with missing/changed data rejects. The ordinary full redo path retains
its original complete-record roll-forward and failure contracts. The
[operational model](../spec/models/v3-tail-intent.md) defines exact
wire, base/target binding, guarded transitions, physical bounds and recovery
retry obligations. No new main format, transactional authority or reader
WAL resolver is introduced.

An optional fresh RootSet preference in the existing catalog writer's final
preparation occurs only after exact size admission and falls back to original
root reuse at capacity. The initial candidate threshold and expected I/O
saving require native comparison and all applicable fault and safety checks.
A deferred anchor/checkpoint mode and grouped acknowledgement require
separate implemented transition witnesses.
