# ADR 0032 — Consume durable V3 reserve credits through the existing WAL

- Status accepted refinement of [ADR 0024](0024-final-paged-htap.md)
- Requirement GFS-FINAL-PAGED-HTAP-001

Keep the ordered V3 after-image WAL and acknowledgment sequence. A writer
can reserve initialized fresh tail pages for later use. A commit can
consume an address from the stable base credits after checking its Reserve
preimage. Replay proves consumed addresses against the immutable base
RootSet after interrupted home writes. Replay checks all unconsumed
credits and exact target membership before writing.

The target boundary reads any target-born reference from its exact frame,
including old physical addresses. It rejects older references to an
overwritten address. The append-only empty-credit case retains direct
frame addressing. Credits originate only at fresh tail IDs. Delayed
reclamation of old content and ordinary SQL admission retain their
separate gates. [Operational model](../spec/models/v3-durable-reserved-credits.md)
