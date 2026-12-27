# ADR 0072 — Read contiguous checked overflow chunks in bounded windows

Accepted on 2026-12-22 for GFS-STORAGE-001.

A native retained snapshot may issue one contiguous physical read for
up to eight consecutive reached overflow chunk addresses. Each
prospective address must come from the already checked immutable
overflow index, fit the requested range and remaining page allowance,
and pass the same file snapshot-coordinate admission. The read is
private, synchronous and bounded. No page bytes are exposed without
the ordinary per-reached-page admission, exact envelope, role, owner,
ordinal and extent checks. Logical page charges and first failures
remain in increasing chunk order. A failed transfer discards the
window and resumes the original single-page read at the reached
coordinate without charging speculative requests.

The generic callback reader, single-page and fragmented strategies
remain valid. The window retains no bytes after the synchronous
value read and changes no page format, snapshot authority, visibility
or WAL sequence. The
[overflow model](../spec/models/v3-overflow-leaf.md#bounded-native-read-windows)
specifies the read-ahead, fault ordering and bounds.
