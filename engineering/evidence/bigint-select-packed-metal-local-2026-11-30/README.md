# BIGINT SELECT, packed ranges and Metal count tiles

Native Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0,
C++23, CMake 4.5.0 and Ninja. Timed builds use standard target settings and
Release `-O3 -DNDEBUG`. The matched CPU reference is commit
`6ecd381a9246df495ba6462750d59d6d17c16996`. SQL probes compile the same benchmark
source in both trees. The codec probe compiles against each revision's codec
using the same flags. The GPU comparison uses two modes in one executable.
[Candidate and probe source hashes](SOURCE_SHA256SUMS)

## CPU query and codec results

| Fixture | Reference median | Candidate median | Candidate wins |
| --- | ---: | ---: | ---: |
| SELECT page, monotone BIGINT threshold | 1,235.5 µs | 61.8 µs | 21/21 |
| SELECT page, irregular BIGINT sign and NULL tags | 1,272.5 µs | 201.2 µs | 21/21 |
| SELECT page, irregular BIGINT IS NULL | 397.1 µs | 94.3 µs | 21/21 |
| Compound aggregate control | 3,881.6 µs | 3,790.5 µs | 18/21 |
| Filtered COUNT control | 85.0 µs | 84.0 µs | 12/21 |
| Partial seven-bit range, dense, 256 rows | 847.7 ns | 104.4 ns | 9/9 |
| Partial seven-bit range, nullable, 256 rows | 680.8 ns | 107.8 ns | 9/9 |

The direct SELECT path binds the BIGINT column and chooses the signed or NULL
matcher once. It charges predicate work before each visited row, including
when OFFSET discards a match. The existing projection, FETCH, ordering and
error paths govern emission. The grouped codec path uses portable unsigned
word operations on eight seven-bit deltas, with an exact seven-byte read,
validity masking and a scalar tail. All 504 matched codec pairs produced the
same digests. Partial-range medians for the tested 17-, 32-, 63- and 64-bit widths
were within 0.5% of the reference. SQL page process-RSS medians differed by
16 KiB. These fixtures time specific query or codec work on one machine.
[SQL samples](https://github.com/gipidevdor/GlifiStore/blob/e5c398e4c01c0708f2ace8dc78f9c85cf55521b8/engineering/evidence/bigint-select-packed-metal-local-2026-11-30/sql-select.csv) · [Codec samples](https://github.com/gipidevdor/GlifiStore/blob/e5c398e4c01c0708f2ace8dc78f9c85cf55521b8/engineering/evidence/bigint-select-packed-metal-local-2026-11-30/column-block.csv)

## GPU count placement

The mode with four threshold pairs per threadgroup reuses the row and validity
loads and writes the same ordered vector of counts as the one-threshold mode.
Each measured sample verifies all output counts against the tagged CPU input.

| 100,000 typed rows | Threshold pairs | One threshold per group | Four thresholds per group | Paired wins |
| --- | ---: | ---: | ---: | ---: |
| Dense | 32 | 0.885 ms | 0.643 ms | 40/40 |
| Nullable | 32 | 0.957 ms | 0.526 ms | 40/40 |
| Dense | 128 | 1.516 ms | 0.842 ms | 39/40 |
| Nullable | 128 | 1.770 ms | 0.904 ms | 40/40 |

On the two 128-pair fixtures, typed preparation plus the first grouped call
took 0.889 and 0.955 ms, compared with 3.262 and 2.453 ms for the fastest
applicable CPU routes. Those figures assume an already open Metal context.
The grouped mode's first context in a process took 53.1 ms at the median.
Including context opening favors the CPU across the tested shapes and sampled
reuse counts. A prepared CPU index completes the warm 128-pair batches in 57.1
and 51.2 µs. The measurements support use with an open context and short series
of large independent threshold batches. SQL dispatch stays on the CPU. The
four-threshold mode remains an explicit experiment while typed SQL batches,
statement charging and ownership integration remain open.
[Metal samples](https://github.com/gipidevdor/GlifiStore/blob/e5c398e4c01c0708f2ace8dc78f9c85cf55521b8/engineering/evidence/bigint-select-packed-metal-local-2026-11-30/metal-tiling.jsonl) · [Full summary](https://github.com/gipidevdor/GlifiStore/blob/e5c398e4c01c0708f2ace8dc78f9c85cf55521b8/engineering/evidence/bigint-select-packed-metal-local-2026-11-30/performance-summary.json)

## Reproduction

Use the Release build options and target names in the
[macOS optimization guide](../../../docs/development/macos-optimization.md).

- For SELECT, copy the candidate `benchmarks/select_rss.cpp` into a scratch
  reference tree at the commit above, then build the SELECT probe in each tree.
  Run `page`, `page_bigint_mixed`, `page_bigint_null`, `aggregate`, and
  `count_bigint_mixed` in fresh processes. Rotate the first workload by pair
  and alternate reference and candidate execution order for 21 pairs of each
  workload. Each child verifies its complete result. Collect peak RSS with
  `/usr/bin/time -l`. The SELECT interval excludes parsing, fixture construction
  and verification.
- For packed blocks, build the same
  [codec probe](../native-point-reopen-cache-codec-2026-11-30/column_block_probe.cpp)
  against each tree's `src/storage/column/bigint_column_block.cpp` using
  `clang++ -std=c++23 -O3 -DNDEBUG -I"$source/include" -I"$source/src"`.
  Run nine alternating fresh-process pairs with no arguments. The probe
  checks exact masks outside timing, and its timed digests agree across builds.
  Compare per-process elapsed time divided by 2,048 iterations.
- For Metal, use four fresh processes, alternating `--compare-tiling` and
  `--compare-tiling=grouped-first`. Ten scored samples per process and shape
  follow five warm-up samples. Each GPU mode runs first in five scored samples
  per shape. Compare paired warm latency after dividing by `calls`. The
  typed lifecycle estimate adds preparation and any CPU index build to the
  observed batch time times the reuse count. For a fresh context, use the setup
  time for the backend opened first. GPU timings include encoding, waiting and
  reading counts. Both GPU modes run on the same input and threshold instances.
  There are 5,760 verified timed records and eight setup records.

## Verification

The 52 native Debug tests passed with fatal ASan/UBSan, including exact ordinary
SELECT reference results in borrowed and materialized modes, projection errors
and windows, and packed mask reference tests for unaligned buffers and group
tails. The Release Metal count test passed with native Metal API validation
enabled. It exercises 371 nonempty calls per mode alongside rejected and empty
inputs, including short batches after larger batches. Scoped Clang-tidy and
the installed consumer passed. Framework inspection places the Metal link on
the experimental executable.
[Native sanitizer tests](asan-tests.log) · [Release Metal test](metal-grouped-release.log) · [Installed consumer](install-consumer.log)
[Source analysis](analyze-native.log) · [Native framework links](linked-frameworks.log) · [Pinned formatting](format.log) · [Documentation policy](documentation.log)
