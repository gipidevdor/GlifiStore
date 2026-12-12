# Follow-up native review

Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0 and
C++23. This extends the local iteration with independent verified scopes.
[Source hashes](SOURCE_SHA256SUMS)

## SQL and API contracts

The parser rejects explicit `NULL` and `PRIMARY KEY` in both declaration
orders. Predicate comparisons between non-NULL TEXT values charge the same
conservative common-length cost as grouping and ordering. Evaluation compares
the string once and preserves SQL NULL semantics, ordered errors and statement
atomicity. The old parser and executor each failed their new regression.
[Regression witness](sql-follow-regression.log)

On the Release equality fixture, the median fell from 495.35 to 281.22 µs.
All eight paired comparisons favored the selected route and verified exact
rows. Strict greater-than also improved. The BIGINT control was near parity.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-followup-local-2026-11-30/sql-text-compare.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-followup-local-2026-11-30/sql-text-compare-summary.txt) · [Comparison setup](sql-text-compare-reproduction.txt)

The variadic API maps a throwing allowed TEXT conversion to `execution`, or
`limit` for `std::bad_alloc`. Rejection leaves public and private statement
state intact. `Decimal` ordering compares equal-scale signed coefficients
directly and uses quotient and remainder for different scales. The independent
oracle covers all scales, signed bounds and ties. The equal-scale median fell
from 11.20 to 1.46 ns and the mixed-scale median from 10.44 to 3.75 ns. All
eight paired comparisons per shape favored the selected route.
[Core witnesses](core-audit-regressions.log) · [Paired observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-followup-local-2026-11-30/decimal-order-paired.csv) · [Instructions](decimal-order-assembly.log)

## V2 recovery

A complete, checked header in an incomplete WAL must bind the selected base
descriptor before the opener can retire it. The previous route accepted a
stale base. The regression verifies typed rejection and exact preservation of
both files. Complete sparse replay reads contiguous unframed page ranges
directly into private target storage and separately checks final padding.
[ADR 0028](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0028-v2-incomplete-wal-binding.md) · [Prior behavior](v2-prior-regression.log) · [Selected behavior](v2-selected-regression.log)

The paired Release probe recovers two changed pages from a sealed redo log,
verifies the complete target and checks retirement. The 16 MiB fixture went
from 21.371 to 21.213 ms with a 1.030× median paired ratio over 16 pairs. The
4 MiB case was near parity by paired ratio. Times include synchronization.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-followup-local-2026-11-30/v2-reopen-paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-followup-local-2026-11-30/v2-reopen-summary.txt)

## Prepared native ordering

Automatic placement checks monotonic keys during packing and returns identity
ordinals for already ordered input. A tail-pair check avoids scanning a long
prefix when the last two keys invert. The host path also validates later tags
and retains stable NULL and duplicate ordering. The GPU-only context records
the matched dispatch cost. All 432 recorded samples checked the complete
stable permutation and placement.

At 100,000 already ordered rows, the median was 2.683 ms for GPU-only and
0.195 ms for automatic placement, with 24 wins in 24 pairs. The random and
last-inverted controls at that size were near parity. The 512-row random
control recorded a small median increase, from 252 to 258 µs. These times cover
the private experimental ordinal path with already open contexts.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-followup-local-2026-11-30/metal-ordered-paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-followup-local-2026-11-30/metal-ordered-summary.txt) · [Build and reproduction](native-reproduction.txt)

## Publication verification

The full native suite ran with ASan/UBSan, reference-engine comparisons and
Metal API validation. A separate build passed the ThreadSanitizer concurrency
suite. An additional two-frame probe separates durable replay from full private
reconstruction that rejects an incorrect CRC before syncing. On this 16 MiB
fixture, median durable replay moved from 23.377 to 22.512 ms. Median rejected
reconstruction moved from 6.334 to 6.217 ms. Physical power-loss qualification
remains open.
[Native tests](publication-verification.log) · [ThreadSanitizer](thread-sanitizer.log) · [Additional replay observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-followup-local-2026-11-30/replay-paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-followup-local-2026-11-30/replay-summary.txt) · [Additional replay reproduction](native-probe-reproduction.txt)
