# ADR 0075 — Alternate durable V3 anchor installations

Accepted for native qualification on 2026-12-22 for GFS-STORAGE-001,
GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.

A V3 successor may select alternating anchor mode. A checked complete
WAL is synchronized before home installation. The existing base anchor
remains in its slot while the writer installs the after-images and target
anchor in the slot selected by the target generation's parity, then
synchronizes main. Truncate and synchronize the WAL before acknowledging
the target. This retains three mandatory full file synchronization
requests per ordinary alternating commit. The native synchronization
primitive, exact after-images, ordered redo checks and WAL retirement
contract are unchanged. Mirrored mode retains the four-request protocol.

The successor's checked RootSet records its complete exact predecessor
anchor, including the predecessor's extent and anchor mode. A stable
alternating pair is either the existing equal pair or the exact adjacent
base and predecessor at their respective parity slots. A complete WAL
can authorize installation while that exact older anchor is still present
or its RootSet is being replaced under the existing retirement rule.
Recovery retains two independently synchronized anchor copies, and repairs
the slot without an exact base or target binding first. Both durable
archives and root sets retain their previous integrity and extent checks.

Mode admission is explicit in the anchor, WAL header and RootSet wire
descriptors. Existing mode-zero files and archives retain their exact
encoding and stable/complete-redo rejection rules. An ordinary SQL
successor may migrate a checked mirrored base to alternating mode in one
commit; subsequent alternating commits retain that mode. Earlier readers
reject the new mode when reached. The owner retains one catalog, allocator,
WAL sidecar and transaction authority. A mode-one stable divergent pair
requires its existing WAL sidecar.

The [operational model](../spec/models/v3-alternating-durable-anchors.md)
defines the exact descriptors, guarded transitions, crash cuts, recovery
binding and qualification obligations. Acceptance of the production
default requires the native exact-byte and fault oracles, integrated
correctness and race tests, and retained paired measurements.
