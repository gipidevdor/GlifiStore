# ADR 0058 — Reclaim unreachable V3 pages through checked maintenance

Accepted on 2026-12-12 for GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.

Explicit maintenance can publish empty Reserve pages at addresses outside
the checked base graph. It excludes prior reader epochs and raw page pins
while determining that graph. It preserves the exact catalog reference and
all reachable bytes. The one V3 WAL and the existing anchor sequence
publish the Reserve credits for later allocation.

The frame, page, anchor and RootSet envelopes stay unchanged. A maintenance
WAL is distinguished by its old-address Reserve frames and restricted to a
successor RootSet and those frames. Complete replay independently verifies
the dead set against the preserved base graph before installing it. A
release supporting predecessor RootSets can reopen an accepted checkpoint
with Reserve credits. Releases predating this decision reject a still-pending
maintenance WAL.

The [operational model](../spec/models/v3-page-reclamation.md) defines
the checked traversal, resource limits and read and replay authorities.
