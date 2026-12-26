# ADR 0104 — V3 bounded pair mutation preparation

## Decision

Extend the established checked pair publication capability to prepare an
exact row-backed pair UPDATE or DELETE from a verified predecessor without
materializing the complete candidate. The existing typed composite predicate
binder, fixed-width assignment work proof and ordinary evaluation establish
the complete statement outcome. A changed pair must be absent in that same
verified predecessor relation. Retain a bounded private selected row and
lazy ordinary reconstruction for follow-on consumers.

The [operational model](../spec/models/v3-bounded-pair-preparation.md) specifies
owner, cardinality, error and work admission, private reconstruction and
publisher refinement obligations. The existing table dependency contract
continues to govern stale and grouped transactions.

## Consequences

The persisted format, pager, transaction authority and durable publication
protocol remain unchanged. Admission is limited to one mutation of an untouched
fixed-width row-backed pair table, with a complete predecessor capability.
Mixed, consolidated, unproved, subsequent and general operations retain the
ordinary evaluation and reconstruction. A cold checkpoint may still incur a
complete census. Native qualification must retain the exact statement, commit,
reopen, resource and error boundaries.

## Native observations

The paired Release campaign accepted 72 exact observations against
`189874f1e7c71f7783b82c4f9c540b000d3f7851`, at 1,000, 10,000, 100,000 and
1,000,000 rows of three nonnullable BIGINT columns. The reopened and
retained-checkpoint profiles measure distinct preparation boundaries.

With a retained checked checkpoint at one million rows, median key-changing
UPDATE preparation fell from 695.740 ms to 107.083 µs and DELETE preparation
from 705.544 ms to 107.250 µs. Their paired candidate/prior ratios were
0.0001540 and 0.0001526. The external reference measured 20.625 µs and
22.916 µs. The separate rolled-back absent mutation that establishes the
retained checkpoint took 480.781 ms in the candidate and 1,184.29 ms in the
prior. This cost remains part of cold transaction admission. In the reopened
profile the first UPDATE preparation took 478.467 ms after the preceding
1,248.26 ms, and the subsequent DELETE fell from 745.257 ms to 114.084 µs.
At 100,000 rows the retained UPDATE and DELETE preparation medians were
67.250 and 103.292 µs, compared with 71.059 and 73.359 ms in the prior.

The one-million-row retained profile measured complete durable UPDATE and
DELETE medians of 14.512 and 11.905 ms, compared with 21.472 and 16.842 ms
in the prior. Median process-attributed writes fell from 377.012 to
219.711 MiB, and median peak RSS remained 14.422 MiB. Its final native file
extent increased by one 16 KiB root to 84.0625 MiB. The external reference
used 29.3867 MiB. Cold reopened negative lookups still required a full
authoritative confirmation, approximately 61.764 ms at one million rows in
the reopened profile, while repeated admitted misses took 2.041 µs.
Multiple private pair mutations, general predicates and row-level pair
conflict refinement remain open.

The [reopened campaign](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-results.md)
and [retained-checkpoint campaign](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-retained-checkpoint-results.md)
retain every raw observation, paired ratio, environment, exact probe source,
link and production manifest identity. The two profiles can be independently
replayed through their retained campaign verifier.
