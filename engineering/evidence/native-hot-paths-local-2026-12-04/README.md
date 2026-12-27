# Native SQL and catalog hot paths on Apple M4

**GFS-EVID-NATIVE-HOT-PATHS-20261204** compares the native Release baseline
`6a864164088a649081a316f6b6d54b14a7b21f28` with the integrated patch
on Apple M4, arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0,
CMake 4.5.1 and Ninja 1.13.2. Both use the normal C++23 Release flags.
File fixtures ran on internal solid-state APFS on AC power. Timed work
ran serially. Other host activity was uncontrolled.
[Host and library](environment.log) · [Run intervals](measurement.log) ·
[Runtime patch and tests](runtime.patch) · [Baseline source](BASE_SOURCE_SHA256SUMS) ·
[Candidate source](SOURCE_SHA256SUMS) · [Baseline compiler commands](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/base-compile-commands.json) ·
[Candidate compiler commands](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/candidate-compile-commands.json)

The original timed results and compiler command records are linked to the
immutable historical revision. This checkout retains the method and native
correctness logs.

## Exact matched workload medians

| Workload | Baseline | Candidate | Paired speedup |
| --- | ---: | ---: | ---: |
| Expanding TEXT UPDATE preparation, 100,000 rows | 14.595 ms | 21.459 µs | 697× |
| Expanding TEXT UPDATE through WAL retirement, 100,000 rows | 37.533 ms | 23.745 ms | 1.57× |
| Unindexed two-key top 16, 1,000 rows | 120.34 µs | 13.82 µs | 8.67× |
| Unindexed two-key top 16, 100,000 rows | 27.843 ms | 7.256 ms | 3.82× |
| ASCII substring LIKE, 32,768 rows | 7.958 ms | 1.975 ms | 4.04× |
| Unicode-scalar LIKE, 32,768 rows | 6.795 ms | 5.012 ms | 1.35× |
| COUNT with direct TEXT equality, 32,768 rows | 3.694 ms | 0.391 ms | 9.45× |
| Warm file open, 100,000 native BIGINT rows | 0.577 ms | 0.495 ms | 1.17× |
| Warm file open, 100,000 keyed BIGINT rows | 0.950 ms | 0.871 ms | 1.09× |

The UPDATE fixture grows the first keyed row's bound value from 4 to 43
bytes. Verify all IDs and TEXT values before close and again after reopen.
Nine balanced triples include an independent reference at version 3.54.1
using WAL, synchronous FULL, fullfsync, checkpoint_fullfsync and explicit
TRUNCATE. At 100,000 rows the reference median through WAL retirement was
11.891 ms. The candidate GlifiStore commit alone was 23.730 ms compared
with 23.043 ms before. The improvement comes from statement preparation.
The ordinary snapshot encoder still emits the complete catalog and detects
changed pages under the existing commit protocol. The 1,000-row control
cut preparation from 221.000 µs to 23.125 µs.
[Transaction raw records](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/transaction/variable-width.jsonl) ·
[Transactions by phase](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/transaction/variable-width-summary.csv) ·
[Exact extent model](../../../docs/spec/models/catalog-size-reuse.md)

The top-16 check verifies IDs, values, order and digest in every pair.
The qualified native sort keeps the ordinary comparator call sequence
and work charges while delaying materialization. At 100,000 rows the
isolated process peak fell from 25.97 MiB to 16.80 MiB. The 32-row
control measured 2.75 and 2.77 µs respectively. The 100,000-row
predicate control selected ordinary ordering and measured 28.39 and
28.71 ms. The admitted path remains a full sort of compact candidates.
[Ordering raw records](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/order/raw.jsonl) · [Ordering medians and RSS](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/order/summary.json) ·
[Ordering controls and exact reproduction](order/reproduction.md)

The TEXT probe compares 12 cases at 1 and 32,768 rows over repeated
unindexed inputs. It checks every returned scalar. The large long-island
case with ordinary pattern preparation measured 22.742 and 20.955 ms.
The one-row long-island case measured 0.865 and 0.878 µs. The large
TEXT process peak rose by 0.125 MiB, from 13.14 to 13.27 MiB, while
the small process peaks were 5.89 and 5.88 MiB.
[TEXT predicate method](text/README.md) · [TEXT raw records](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/text/paired.jsonl) ·
[TEXT latency](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/text/summary.csv) · [TEXT process peaks](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/text/peak.csv)

The reopen control isolates the aligned private decoder-block append from
the rest of the patch. It changes only the delta directory header
used to compile the original codec. The 24-row file control measured
81.833 and 82.208 µs. Whole-process peak for the native 100,000-row file
case was 8.86 MiB in both binaries. These warm opens still validate and
decode the complete snapshot.
[Reopen method and oracle](reopen/method.md) · [Reopen raw records](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/reopen/paired-reopen.jsonl) ·
[Decode, open and RSS](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-hot-paths-local-2026-12-04/reopen/reopen-summary.csv)

All timing ratios are derived within the declared paired population.
The reopen CSV reports candidate over baseline. The table shows its
reciprocal as speedup. Whole-process high-water marks include setup.
The durable intervals measure the recorded software boundaries, and the
reopen intervals assume a warm OS page cache.

## Integrated verification

The candidate passed all 79 native Release tests, all 76 ASan/UBSan tests
and all 11 ThreadSanitizer profile tests. The last profile includes the
file concurrent-writer suite. Differential SQL tests run in Release and
ASan/UBSan. Instrumented timings are outside the benchmark populations.
[Release](release-tests.log) · [ASan and UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](tsan-tests.log) · [Artifact manifest](SHA256SUMS)

## Reproduction

Use two native build trees. Check out the baseline and apply the retained
patch to a second copy, then check the corresponding source digests.
Configure Release, export compiler commands and enable the independent
reference development dependency as in the
[stock comparison build guide](../../../docs/development/reference-comparison.md).
Use the same pinned formatter and native package for both builds.

Build the existing variable-width probe against each archive using
the [adapter](../native-reference-complete-local-2026-12-01/build-adapter.py)
and [probe](../native-reference-comparison-local-2026-12-02/extended/variable-width.cpp).
Copy the probe to scratch before calling the adapter because the adapter
records its compiler command next to the source. Use an empty database
directory and a new results directory.

```sh
python3 transaction/run-transaction.py "$PRIOR_OBSERVER" "$PRIOR_BINARY" \
    "$CANDIDATE_BINARY" "$DATABASE_SCRATCH" "$RESULTS" "$BASE_REVISION"
```

Set `PRIOR_OBSERVER` to the prior campaign's checked variable-width
driver. See the linked probe-specific method for each other workload.
Execute the population runners serially. The retained Release tests
and instrumentation runs are separate from the timing populations.
