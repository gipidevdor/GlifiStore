# Native comparison in Release on Apple M4

**GFS-EVID-NATIVE-REFERENCE-COMPARISON-20261202** measured revision
`3ea263cd5a270a99961fd9dcd631a6d7fd4c44fd` in a clean detached worktree on
macOS 27.2.1 (26B131), arm64, Mac16,3, with Apple Clang 21.0.0, SDK 27.2,
CMake 4.5.1 and Ninja 1.13.2. The reference library was version 3.54.1.
File experiments used the internal solid-state APFS volume on AC power.
Timed programs ran serially from 21:38:25 to 21:39:37 UTC. Other host
activity was uncontrolled. The native
Release test profile passed all 79 tests.
[Host and library identity](environment.log) ·
[Build configuration](configure.log) ·
[Archived compiler commands](https://github.com/gipidevdor/GlifiStore/blob/302470ae7b8e69df77ff23c643cae66985e73580/engineering/evidence/native-reference-comparison-local-2026-12-02/compile_commands.json) ·
[Release test log](release-tests.log) ·
[Measured source hashes](SOURCE_SHA256SUMS) ·
[Artifact hashes](SHA256SUMS)

The archived compiler commands have SHA-256
`72b0dbcd76ebb5896a40fe9ebcb8e1de43e2492ac39d5a839409f5103c9ea0d3`.

## Workloads and verification

| Population | Input rows | Observations and checked result |
| --- | --- | --- |
| [Stock](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/stock/stock-summary.csv) and [raw observations](https://github.com/gipidevdor/GlifiStore/tree/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/stock/raw) | 1,000, 10,000, 50,000, 100,000 per table | 144 pairs, memory/file, bulk INSERT and fixed-width point UPDATE. Check exact COUNT/SUM/SUM or every key and value as applicable, and persistence after reopen. |
| [Prepared INSERT](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/prepared/prepared-insert-summary.csv) and [raw observations](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/prepared/prepared-insert.jsonl) | 1,000 and 100,000 | 24 ordered triples in memory, up to 128 rows per statement. Identical bound batches, one transaction and exact aggregate verification. Reference fresh and reuse modes include initial statement preparation. |
| [Warm reads](reads/README.md), [summary](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/reads/summary.csv) and [raw observations](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/reads/paired.jsonl) | Memory 1,000, 50,000, 100,000. File 1,000 and 100,000. | 45 paired matched cohorts and nine paired automatic-participation controls. Verify exact labels, rows and order per query and digests across engines and statement modes. |
| [LIKE and COUNT](predicates/README.md), [summary](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/predicates/summary.csv) and [raw observations](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/predicates/paired.csv) | 1 and 32,768 | 486 exact timing records with nine workloads in each of three modes and nine balanced sets. See [process peaks](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/predicates/peak.csv) and [automatic repreparations](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/predicates/reprepare.csv). |
| [Eight UPDATEs and warm reopen](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/extended/extended-summary.json) and [raw observations](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/extended/batch8-reopen-paired.jsonl) | 50,000 and 100,000 | 36 pairs, memory/file. Seven distributed keyed replacements plus one overwrite in the same transaction. Verify exact rows and first reopen result. |
| [Variable-width TEXT UPDATE](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/extended/variable-width-summary.json) and [raw observations](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/extended/raw/variable-width-paired.jsonl) | 1,000 and 100,000 | 18 pairs on file. The first key's TEXT grows from 4 to 43 bytes. Verify all IDs and values before close and after reopen. |
| [Bounded paged](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/extended/extended-summary.json) and [raw observations](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/extended/point512-paired.jsonl) | 512 | 18 pairs on file, nine with each GlifiStore layout. Check the paged format before mutation and after reopen for the opt-in population. |
| [Isolated process RSS](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/extended/rss-summary.json) and [raw observations](https://github.com/gipidevdor/GlifiStore/blob/beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4/engineering/evidence/native-reference-comparison-local-2026-12-02/extended/raw/isolated-rss.jsonl) | 50,000 and 100,000 | 36 pairs in separate processes, memory/file. The process peak includes fixture setup, insertion, aggregation, any file reopen and verification. |

Matched runs used one GlifiStore participant. The paired comparisons use
exact result oracles, exclude fixture construction from timed intervals
and retain the individual observations. The stock command uses nine
pairs per configuration. File fixtures read back WAL, synchronous FULL,
fullfsync, checkpoint_fullfsync and automatic checkpoint disabled from
the reference. GlifiStore completes its normal durability protocol.
The reference checkpoint uses TRUNCATE. Commit-only reference times
have live WAL frames. Compare the inclusive times to study the two
protocols through WAL retirement. File extents report file size at the
recorded boundary and do not measure write traffic.

## Median latencies

| Workload | GlifiStore | Reference | Reference with a reused statement |
| --- | ---: | ---: | ---: |
| 100,000-row INSERT transaction in memory | 0.819 ms | 26.947 ms | |
| 100,000-row INSERT reuse control in memory | 0.867 ms | 26.579 ms | 9.918 ms |
| 100,000-row INSERT transaction on file through WAL retirement | 18.923 ms | 46.940 ms | |
| COUNT/SUM/SUM over 100,000 rows in memory | 85.416 µs | 4.543 ms | |
| Point UPDATE in memory at 100,000 rows including commit | 5.333 µs | 5.250 µs | |
| Fixed-width UPDATE on file at 1,000 rows through WAL retirement | 13.988 ms | 11.057 ms | |
| Fixed-width UPDATE on file at 100,000 rows through WAL retirement | 13.985 ms | 11.002 ms | |
| Expanding TEXT UPDATE on file at 1,000 rows through WAL retirement | 14.971 ms | 11.070 ms | |
| Expanding TEXT UPDATE on file at 100,000 rows through WAL retirement | 37.554 ms | 11.021 ms | |
| Eight fixed-width UPDATEs on file at 100,000 rows through WAL retirement | 14.990 ms | 12.952 ms | |
| Warm reopen and first exact keyed SELECT at 100,000 rows | 1.641 ms | 0.448 ms | |

The prepared INSERT comparison has its own balanced triples. In the stock fixed-width 100,000-row file workload, reference COMMIT
with live WAL took 7.914 ms and left 4,152 bytes in the WAL. Reference
COMMIT and TRUNCATE took 10.992 ms together. The corresponding
GlifiStore COMMIT inclusive of retirement took 13.973 ms. The fixed-width
path stages the changed BIGINT cell and generation and updates the
snapshot checksum from the changed bytes. The variable-width path stages
an ordinary catalog generation and encodes the complete catalog at commit,
then compares logical pages before emitting changed page images. The
normal protocol requests four file synchronizations across WAL, root
publication and retirement. The campaign times protocol intervals.
[Storage model](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/storage-v2.md)
For the 100,000-row expanding TEXT case, GlifiStore median preparation
was 14.114 ms and commit was 22.734 ms. Medians of separately measured
phases need not add to the median of their paired totals.

| Warm read over 100,000 in-memory rows | GlifiStore | Reference | Reference with reuse |
| --- | ---: | ---: | ---: |
| Key present | 0.278 µs | 1.524 µs | 0.397 µs |
| Key absent | 0.224 µs | 1.356 µs | 0.269 µs |
| Ordered key window of 16 | 0.971 µs | 4.043 µs | 1.999 µs |
| Filtered COUNT on unindexed BIGINT data | 32.503 µs | 2,937.178 µs | 2,928.126 µs |
| Top 16 ordered by an unindexed value | 27.633 ms | 4.490 ms | 4.470 ms |

The automatic participation control reduced the 100,000-row BIGINT
filtered COUNT median from 32.599 µs to 9.776 µs. Its key and ordering
cases stayed close to the single-participant values. The character
predicate fixtures use ordinary row placement. With 32,768 rows the
reference with reuse ran a prefix LIKE in 1.731 ms, a substring LIKE
in 2.322 ms and a direct text-filtered COUNT in 1.559 ms. Corresponding
GlifiStore medians were 3.113 ms, 8.232 ms and 3.656 ms. The two
filtered COUNT fixtures exercise different predicates and layouts.
The unindexed top-16 traverses the input, materializes results and orders
all candidates before slicing the window in this GlifiStore revision.
The reference bytecode keeps an ordered set of at most 16 candidates for
the same query on the unindexed schema.
[Reference top-16 bytecode](reads/top16-program.json)

The warm reopen fixture compares open plus the first keyed lookup
because the engines divide loading work differently across those calls.

## Storage and memory

At 100,000 rows the isolated BIGINT bulk/aggregate peak was 14.48 MiB
versus 15.02 MiB in memory, and 16.38 MiB versus 15.17 MiB on file.
At 32,768 rows in the character predicate processes, the respective
peaks were 13.02 MiB and 10.00 MiB with reference reuse. These measurements
include both probe and fixture setup and observe the process high-water mark.

The 100,000-row fixed-width keyed UPDATE fixture occupied 1.75 MiB
versus 1.02 MiB after close. The expanding TEXT fixture occupied 1.75 MiB
versus 2.74 MiB. At 512 keyed rows the GlifiStore total median was
15.045 ms for the default layout and 14.995 ms for the opt-in paged
layout, with extents of 48 KiB and 80 KiB respectively. The two layout
populations have separate reference controls. These medians establish
the bounds of this observation, with no established advantage for the
paged layout at this size.

## Reproduction

Use a clean detached worktree at the measured revision, an installed
native reference package with development headers, the pinned native
formatter and a new scratch directory. The script runs the Release
tests, builds the supplementary probes, and executes the timed
populations serially.

```sh
sh reproduce.sh "$MEASURED_WORKTREE" "$REFERENCE_PREFIX" "$NEW_SCRATCH"
```

The stock matrix and supplemental probes are bounded by the
[comparison model](../../../docs/spec/models/reference-comparison.md).
The results apply to the stated fixtures, amounts, cache states, API
paths and effective settings. Cold boot, concurrent clients, production
capacity, failure qualification, sustained throughput and individual
hardware flush latencies are outside this campaign. The current storage
and SQL implementation retain their separately documented admission
limits and residual risks.
