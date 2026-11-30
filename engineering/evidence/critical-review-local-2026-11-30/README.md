# Cross-layer native review

The four refinements use the existing SQL, transaction and persistence authority.
The frozen source is commit `6a4de7fd1b1cd8e6fb3f57aad0b1517dfb8766ca` with the
recorded patch applied. The production changes and regression bodies were also
exercised together in the working source with the concurrent changes available
at the time of the integration build.
[Patch](critical-source.patch) · [Frozen source hashes](SOURCE_SHA256SUMS)

| Area | Checked change | Evidence |
| --- | --- | --- |
| SQL mutations | Reject known excessive INSERT table cells before VALUES rows are allocated. Reject UPDATE after retained TEXT alone exceeds the snapshot bound. Prior private writes and published visibility are preserved. | [Engine regression](../../../tests/engine_tests.cpp) · [Model](../../../docs/spec/models/borrowed-select-input.md#private-mutation-staging-bounds-i) |
| Catalog decode | Borrow stable candidate key cells during duplicate detection and discard the set before publishing the table. Check base and delta ownership, including more than one delta block and failure precedence. | [Catalog regression](../../../tests/catalog_tests.cpp) · [Model](../../../docs/spec/models/catalog-ordered-bigint-keys.md#borrowed-membership-during-decoding-i) |
| Consolidation | Check the pinned catalog before allocating a private copy. Check both plans, an older reader, a pending writer and the exact durable generation count. | [Writer regression](../../../tests/concurrent_writer_tests.cpp) · [Model](../../../docs/spec/models/catalog-wide-consolidation.md) |
| CLI | Convert DOUBLE using a bounded locale-independent representation. The old CLI printed two adjacent values as `1`; the new process check distinguishes them and preserves the sign of zero. | [Process check](../../../cmake/CheckCliSession.cmake) · [Previous output](cli-reference.log) |

## Paired macOS measurements

Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2 and Apple Clang 21.0.0.
Fresh native Release processes use paired fixtures and exact result checks.
Only the target translation unit differs between arms of each experiment.

| Scope | Reference median | Selected median |
| --- | ---: | ---: |
| Consolidation with no eligible table, mixed ROW/COLUMN state | 466.663 ns | 48.592 ns |
| Consolidation with no eligible table, one ROW table with 10,000 columns | 351.919 µs | 47.363 ns |

All timed consolidation calls had zero eligible tables.
[No-op results](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/critical-review-local-2026-11-30/consolidation/no-op-consolidation-paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/critical-review-local-2026-11-30/consolidation/no-op-consolidation-summary.txt) · [Reproduction](consolidation/no-op-consolidation-reproduction.txt)

The reopen probe uses 24 MiB v2 files containing 48 distinct TEXT primary keys.
It checks every returned byte and ensures the input file is unchanged.

| Layout | Reference peak RSS | Selected peak RSS | Reference open | Selected open |
| --- | ---: | ---: | ---: | ---: |
| Mixed base and delta | 75.578 MiB | 50.672 MiB | 12.375 ms | 10.077 ms |
| Delta only | 75.594 MiB | 50.703 MiB | 12.315 ms | 9.878 ms |

These are per-shape medians across eight alternating pairs. The process peak
includes the encoded and decoded catalog bytes that v2 still retains.
[Reopen results](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/critical-review-local-2026-11-30/reopen/catalog-reopen-paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/critical-review-local-2026-11-30/reopen/catalog-reopen-summary.txt) · [Reproduction](reopen/catalog-reopen-reproduction.txt)

## Verification

The native integration build passed 59 CTest cases with ASan/UBSan, Metal API
validation and the configured reference engine. The installed consumer passed.
The separate ThreadSanitizer concurrency selection passed eight checks.
[Sanitizers](integration-asan.log) · [ThreadSanitizer](integration-tsan.log) · [Installed consumer](install-consumer.log)

On the fixed source, clang-tidy completed the scoped analysis, and coverage
ran 48 cases with 32 separate executable reports. The transition extract
records both accepted and rejected mutation guards, duplicate-key outcomes
and both consolidation paths. The defensive already-invalid row geometry and
DOUBLE formatting failure successors were outside the exercised valid-input
paths. Bounded ASan/UBSan fuzzing completed 10,000 SQL frontend inputs, 10,000
catalog decoder inputs and 1,162 snapshot inputs within the file harness time
budget.
[Commands and scope](native-verification.txt) · [Analysis](static-analysis.log) · [Coverage run](coverage-run.log) · [Transition extract](coverage-transitions.log) · [Fuzzing](fuzz.log)
