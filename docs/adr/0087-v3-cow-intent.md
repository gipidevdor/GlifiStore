# ADR 0087 — Metadata-only fresh-tail COW publication

Accepted and implemented for optional native qualification on
2026-12-22 for GFS-STORAGE-001, GFS-TX-001 and
GFS-FINAL-PAGED-HTAP-001.

For an admitted strictly fresh immutable tail, remove redundant full
page images from the durable sidecar. Preserve an explicit checked
metadata-only prepared marker that binds the exact base and target
anchors, fresh extent, ordered page image digest and full logical WAL
quota. Publish the exact target parity anchor with the data in one
main-file synchronization after the prepared marker synchronization.
Retire and synchronize the marker before acknowledgement. This requires
three full synchronization requests in ordinary successful publication
and 160 bytes of WAL metadata, with no full-image redo transfer.

The marker allows a partial or torn provisional tail and premature
valid target anchor to be reconciled only under the exact untouched
base anchor and verified base boundary. An incomplete or checksum-
mismatching provisional tail permits that precise rollback; a complete
checked tail can be installed. An I/O error, a conflicting valid peer
or a contradictory checked base rejects. Prior acknowledged generations
remain bound by the existing strict empty-WAL admission. An acknowledged
success requires the marker to retire, and the next writer starts only
after retirement. Arbitrary external replacement or resurrection of
commit evidence and physical-media persistence remain outside the
native crash assumptions.

The [operational model](../spec/models/v3-cow-intent.md) defines the
wire discriminator, guarded transitions, recovery ordering and bounds.
The existing V3 main-file encodings, transactional authority, immutable
reader scope and full logical admission remain in force. Old-address
mutations, credits and other inadmissible shapes keep ordinary existing
transport. The previous separately sealed fresh-tail mode retains its
own wire and recovery contracts. The new profile is opt-in and its
adoption requires exact native correctness, fault and performance
witnesses. Storage may install an independently prepared single group
successor under the same protocol; logical participant validation,
grouping and failure settlement belong to their own transaction model.

[ADR 0097](0097-v3-installed-redo-retirement.md) later permits optional
acknowledgement after the same complete home barrier, with a retained
marker and mandatory retirement before any successor. Its scope and
post-synchronization assumptions are specified separately.
