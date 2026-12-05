# Prepared predicate and CLI refinements

The before source is the [predicate campaign source](../source.patch) at
the [recorded digests](../SOURCE_SHA256SUMS). The [refinement patch](source.patch)
applies to that source. The [candidate digests](SOURCE_SHA256SUMS) identify
the measured implementation. The host was Apple M4 arm64, macOS 27.2.1,
SDK 27.2 and Apple Clang 21. [Environment](environment.log)

The SELECT executor chooses one residual matcher before each row scan.
The bounded BIGINT row matcher resolves columns and parameters before
traversal. Fixed temporal bounds are normalized once. A fixed OVERLAPS
cardinality charges all logical predicate visits and reads no input rows.
The ASCII SIMILAR matcher uses a compact character mask for eligible
transitions. The CLI uses the same command descriptors for exact matching
and help, including the existing quit transition and exit outcomes.

## Matched reference comparison

All inputs are in memory with one GlifiStore worker. Each of the fourteen
cohorts uses five serial process triples, with a warmed query and an exact
count oracle. The reference column below uses the reused statement. The
raw results also include fresh reference preparation and finalization.
[Method and reproduction](comparison/predicate-compare-method.md) ·
[Observations](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/refinements/comparison/raw.jsonl) · [Complete summary](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/refinements/comparison/summary.csv)

| Predicate and input size | Prior | Candidate | Reference reused |
| --- | ---: | ---: | ---: |
| Equality, 100,000 packed BIGINT rows | 9.507 ms | 0.718 ms | 2.430 ms |
| Equality, 100,000 nullable BIGINT rows | 9.506 ms | 1.223 ms | 2.584 ms |
| Lexical comparison, 100,000 packed BIGINT rows | 10.882 ms | 0.715 ms | 3.401 ms |
| Lexical comparison, 100,000 nullable BIGINT rows | 10.923 ms | 1.187 ms | 3.604 ms |
| SIMILAR ASCII prefixes, 100,000 rows | 3.567 ms | 2.738 ms | 20.751 ms |
| SIMILAR repeated ASCII alternatives, 4,000 rows | 2.654 ms | 0.392 ms | 1.774 ms |
| Nullable OVERLAPS, 100,000 rows | 2.839 ms | 2.574 ms | 16.873 ms |

The tuple SQL is identical. The text reference uses case-sensitive GLOB
expressions equivalent on the admitted ASCII fixtures. The period reference
normalizes integer day offsets using CASE and evaluates the equivalent
WHERE decision on the tested DATE coordinate domain. These timing rows
capture the stated algorithms and syntax on matched fixtures. Peak RSS
includes setup. On nullable equality at 100,000 rows the measured peaks
are 12.250 MiB for the candidate and 7.641 MiB for the reference. Packed
equality measures 7.641 and 7.672 MiB respectively.

## Native controls

On 4,096 rows the wide ASCII alternative median fell from 4.111 to
0.686 ms. The Unicode control went from 1.085 to 1.065 ms. Process
peaks rose by 16 to 48 KiB in the text controls. These comparisons
measure the integrated dispatch and matcher changes.
[SIMILAR method](similar/README.md) · [Observations](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/refinements/similar/raw.jsonl) ·
[Summary](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/refinements/similar/summary.csv)

A fixed true OVERLAPS on an in-memory table with 100,000 rows went from
1.057 ms to a warmed median of 0.250 µs. Its count equals every input row.
The native before and after runs each use the same fixed predicate and
checked count. To reproduce, apply the
[fixed predicate patch](fixed-overlap/fixed-predicate.patch) to copies of the
[parent OVERLAPS probe and runner](../overlaps/). Build the probe against
the prior and candidate archives and invoke the patched runner with both
executables. [Observations](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/refinements/fixed-overlap/raw.jsonl) ·
[Summary](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/refinements/fixed-overlap/summary.csv) · [Measured executables](fixed-overlap/binaries.sha256)

Release and ASan/UBSan each passed 80 tests. The TSan concurrency
profile passed 12 tests, followed by the concurrent writer fault check
and its format prerequisite. Both before and candidate source identities
were reconstructed from their patches and verified byte for byte.
[Release](release-tests.log) · [ASan/UBSan](sanitizer-tests.log) ·
[TSan](tsan-tests.log) · [Writer fault](tsan-writer-tests.log) ·
[Campaign artifact checksums](../SHA256SUMS)
