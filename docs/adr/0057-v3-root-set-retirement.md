# ADR 0057 — Reuse the immediately previous V3 RootSet

Accepted on 2026-12-12 for GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.

An eligible writer can return the immediately previous RootSet address to
use by writing the next RootSet there. The base RootSet retains the exact
preceding RootSet reference and remains readable throughout redo. The two
anchors and the WAL keep their existing publication sequence. A retained
old epoch or outstanding page pin makes the candidate use the ordinary
tail.

The V3 RootSet accepts a 16-byte suffix with the retired reference after
the ordered Reserve IDs. Roots with no witness keep their existing bytes.
An implementation predating this decision rejects roots with the suffix.
The format keeps the existing page and WAL envelopes. Snapshot reachability,
checked reopen and the restricted write authority are specified in the
[operational model](../spec/models/v3-root-set-retirement.md).
