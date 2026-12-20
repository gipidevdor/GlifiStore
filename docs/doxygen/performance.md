# Performance {#performance}

@tableofcontents

Use the @subpage performance_results "Complete performance results" to review the
latest retained measurements, the latency distributions by profile and the
links to raw observations, telemetry and reproduction commands. This page
records the 20 December 2026 comprehensive baseline, the subsequent paired
analytical optimization on the same host, and the remaining priorities.

## Analytical operator iteration, 20 December 2026 {#performance_analytic_iteration}

The paired native Release campaign compares the exact preceding revision
`42b34392ded75e1e10c3a2fac1613ef4fefd003d` with the optimized source. All
**130 observations across eight matched profiles** verified their result
oracles. The offline validator independently recomputed 1,150 statistical
summary rows. It includes analytical shapes of 1,000, 10,000 and 100,000 rows
and five durable scale shapes through 1,000,000 rows and 30 columns.

Three changes address the largest analytical gaps. Nonindexed ordering on
admitted direct, nonnullable BIGINT projections retains a compact signed
payload and ordinal permutation within the existing combined 4 MiB allowance.
The qualified comparison and work accounting are preserved. Ranked queries
with an admitted short primary-key interval reuse the checked dense extent
and seek to the selected rows, or perform a checked selective scan before
retaining up to 128 rows. Indexed JOIN intermediates batch private I/O in
16 KiB windows and reuse checked group lookups for up to 16 recurring signed
keys, preserving the original member order and comparison debit.

The values below are medians across the three independent 100,000-row
analytical observations per arm. Each observation evaluates the same five
queries three times, with the original preparation and durability boundaries.

| Metric | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Complete nonindexed ordering | 4,410.951 → 41.239 ms | 4,402.804 → 42.225 ms | 33.724 ms |
| Grouped JOIN | 1,538.169 → 121.159 ms | 1,537.728 → 123.030 ms | 23.734 ms |
| ROW_NUMBER, 128 rows | 381.276 → 0.102 ms | 385.073 → 0.133 ms | 0.128 ms |
| Full materialized scan | 24.647 → 23.309 ms | 26.827 → 25.250 ms | 11.021 ms |
| Bounded three-relation JOIN | 166 → 144 µs | 260 → 243 µs | 42 µs |
| Complete process CPU | 19.105 → 0.582 s | 19.084 → 0.594 s | 0.232 s |
| Process-attributed energy | 23.024 → 0.787 J | 23.088 → 0.804 J | 0.324 J |
| Process peak RSS | 37.609 → 28.547 MiB | 35.969 → 37.188 MiB | 26.594 MiB |

Ordering is about 107 times faster in delta and 104 times faster after
consolidation. Grouped JOIN improves 12.7 and 12.5 times. Ranking in the
analytical sequence improves approximately 3,740 and 2,906 times. The delta
ranking median is below the reference median. Complete nonindexed ordering
now takes 1.22 and 1.25 times the reference duration, and grouped JOIN takes
5.10 and 5.18 times. Short ranking windows depend on verified bounds and
the owning generation. First and repeated reopened queries have their own
measurement boundaries.

An isolated native owner control adds 36 paired process observations and
180 fully verified ranking calls across the three analytical sizes. At
100,000 rows the following medians include the complete owning SELECT and
exclude load, reopen and the result oracle. A fresh reopened owner has no
prior query observation. The operating system controls its filesystem cache.

| Ranking phase, 100,000 input rows | V3 delta before → after | V3 consolidated before → after |
| --- | ---: | ---: |
| First query after publication | 385.612 → 0.241 ms | 395.498 → 0.302 ms |
| First query after reopening | 386.159 → 8.678 ms | 388.485 → 11.504 ms |
| Repeated query after reopening | 385.311 → 0.082 ms | 390.386 → 0.108 ms |

The first reopened query validates the source and establishes the observed
extent. Repeated qualified calls read only the selected complete rows. All
owner-control medians improved. One of the three 1,000-row consolidated
first-reopen ratios is above one, at 1.353. The full report preserves that
spread and the process RSS observations.

The million-row delta SQL load remains about 350,238 rows/s and its peak
RSS is 13.422 MiB. The consolidated load before commit remains about
349,886 rows/s and its process peak RSS is 14.266 MiB. The reported main-file
logical lengths and allocated bytes match within every paired native
observation. Some
microsecond-scale repeated-call medians increased, including consolidated
COUNT and point lookup. The @ref performance_results "complete paired report"
retains the independent medians, within-pair ratio spread, resource counters
and exact source identity. The previous comprehensive report remains linked
from the baseline below.

## Accepted baseline, 20 December 2026 {#performance_baseline}

The native Release campaign `GFS-EVID-NATIVE-V3-COMPREHENSIVE-20261220` ran on
an Apple M4 arm64 host with 10 logical processors, 16 GiB RAM, macOS 27.3
(26C62), APFS and Apple Clang 21.0.0. All **213 observations across 25 profiles**
passed their exact result oracles. An independent validator verified the 202
source files, four binary identities and 4,991 rows of the statistical
summary. The measured source manifest has SHA-256
`6fd89696d2a8e706c59dd9ea2cb71380261957d16efb8247d9d0d5b13c220a07`.
See the [complete comprehensive report](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/results.md)
for the original 25-profile tables and retained observations.

The three comparable profiles use V3 delta storage, V3 explicitly consolidated
storage and an independent external SQL reference engine. The tables report
medians across independent observations. Times include the stated operation
boundaries. The load profiles report commit and checkpoint separately and
retain the explicit consolidation interval.

## Comprehensive baseline scale and persistent storage {#performance_scale}

The million-row, 30-column fixture contains 30 million logical BIGINT cells.
It uses three independent observations per engine profile.

| Metric | V3 delta | V3 consolidated | External reference |
| --- | ---: | ---: | ---: |
| SQL loading (rows/s) | 350,775 | 350,559 | 311,307 |
| Commit and checkpoint | 1.047 s | 1.064 s | 0.111 s |
| Durable loading before consolidation (rows/s) | 256,304 | 255,327 | 300,919 |
| All prescribed loading phases (rows/s) | 256,304 | 167,456 | 300,919 |
| Peak resident memory (RSS) | 13.562 MiB | 14.297 MiB | 11.906 MiB |
| Main-file logical extent | 354.984 MiB | 743.922 MiB | 89.723 MiB |
| Process-attributed writes / logical SQL payload (bytes/byte) | 5.897 | 12.240 | 0.881 |
| Total process CPU | 4.221 s | 6.041 s | 5.107 s |
| Process-attributed energy | 5.487 J | 7.366 J | 6.692 J |

The delta load itself exceeds the reference rate. The durable end-to-end
rate remains below the reference. The commit interval, written bytes and
persistent extent make up the principal measured storage gaps. The additional
consolidation phase ends with verified column-layout results and has its own
durability and space costs. See @ref storage_format and @ref database_schema
for the respective persistence and placement contracts.

## Comprehensive baseline query latency {#performance_queries}

The following queries run against the million-row fixture. First-call and
repeated execution are separate populations. Repeated queries can use exact
results or proofs retained for the admitted owner and generation. P50 is the
median of the per-process repeated samples. It describes five calls per
process for these workloads.

| Metric | V3 delta | V3 consolidated | External reference |
| --- | ---: | ---: | ---: |
| COUNT after publication, first call | 115.58 µs | 122.33 µs | 24.370 ms |
| COUNT repeated, P50 | 0.958 µs | 0.875 µs | 23.745 ms |
| Filtered SUM, first call | 158.539 ms | 108.538 ms | 60.292 ms |
| Point lookup, first call | 90.583 µs | 299.125 µs | 85.375 µs |
| Point lookup repeated, P50 | 2.250 µs | 2.125 µs | 21.833 µs |
| Ordered range, 128 rows, first call | 198.541 µs | 646.667 µs | 177.208 µs |
| Ordered range repeated, P50 | 33.750 µs | 34.417 µs | 137.334 µs |
| Reopen | 5.031 ms | 4.891 ms | 0.952 ms |

The first COUNT measures the published owner after commit or consolidation.
Initial reads on reopened files have their own measured cost in the full
report. Filesystem caches remain controlled by the operating system.

The analytical and mutation fixtures use independent shapes and workloads.
Durable UPDATE P99 denotes the median of the per-process nearest-rank
percentiles over 100 attempts on a 1,000-row fixture.

| Metric | V3 delta | V3 consolidated | External reference |
| --- | ---: | ---: | ---: |
| Durable UPDATE, P99 | 23.825 ms | 22.769 ms | 15.957 ms |
| Materialized full scan, 100,000 rows | 24.732 ms | 26.371 ms | 10.676 ms |
| Complete nonindexed ordering, 100,000 rows | 4.394 s | 4.404 s | 33.945 ms |
| Grouped JOIN, 100,000 input rows | 1.546 s | 1.544 s | 23.787 ms |
| ROW_NUMBER, 100,000 input rows, 128 emitted | 382.061 ms | 386.987 ms | 125.583 µs |

## Comprehensive baseline concurrency, recovery and larger-than-RAM data {#performance_concurrency}

Eight-client access uses 10,000 rows. The read-only profile offers 256
attempts per client. The mixed profile uses a finite workload of 32 attempts
per participant. Its writer completion rate includes the final checkpoint.
CPU occupancy uses 100% as one occupied CPU and can exceed 100% when work
runs in parallel. At eight read-only clients the delta observes about 108%
CPU occupancy, while the reference observes about 618%.

| Metric | V3 delta | V3 consolidated | External reference |
| --- | ---: | ---: | ---: |
| Read-only throughput, eight clients (op/s) | 28,516 | 16,912 | 302,558 |
| Read-only completion P99, eight clients | 44.084 µs | 63.292 µs | 111.584 µs |
| Mixed writer throughput including checkpoint (op/s) | 61.75 | 61.11 | 250.12 |
| Recovery parent elapsed, 10,000 rows | 7.457 ms | 7.328 ms | 9.636 ms |

Completion latency distributions and total throughput keep their separate
populations. The recovery control interrupts a child process with committed
and uncommitted changes. Every recovered result matches the oracle. The native
commit already retired the WAL; the reference retains committed frames for
reopen. Physical power-loss behavior requires separate qualification.

The 17 GiB logical TEXT profile exceeds the host's 16 GiB of physical RAM.
It uses 544 independent partitions of 32 MiB and verifies all 139,264 values
across them. Each partition opens, loads, closes and reopens for verification.
There is one independent observation per engine profile.

| Metric, 17 GiB logical payload | V3 delta | V3 consolidated | External reference |
| --- | ---: | ---: | ---: |
| Complete read with open and verification | 82.892 s | 91.407 s | 16.110 s |
| Process peak RSS | 55.98 MiB | 82.23 MiB | 46.58 MiB |
| Main files | 21.366 GiB | 42.666 GiB | 17.071 GiB |
| Process-attributed energy per logical GiB | 4.539 J | 7.900 J | 7.215 J |

These observations attest verified data across separately owned partitions
and bounded process residency; single-relation capacity and variance between
processes at this extent remain further measurement obligations.

## Remaining optimization priorities {#performance_priorities}

The project targets parity on each reviewed comparable workload, with a
fivefold stretch goal on explicitly admitted workloads. The measured gaps
and the analytical iteration suggest the following work order. Each proposed
improvement requires its own correctness checks, algorithmic bounds and
matched performance evidence.

| Priority | Observed gap and work to investigate |
| --- | --- |
| 1. Concurrent readers and writers | The comprehensive reference read-only throughput at eight clients is about 10.6 times delta throughput and 17.9 times consolidated throughput. Investigate file authority contention, reusable read preparation, worker admission and work distribution. Preserve one transactional authority and snapshot visibility. |
| 2. Commit, file space and write traffic | Million-row paired commit and checkpoint take approximately 9.4 to 9.5 times the reference duration. Logical file lengths reach approximately 4.0 and 8.3 times the reference. Profile private staging, WAL transport, main-file application and page reuse. Preserve commit ordering, recovery and checked boundaries. |
| 3. Grouped JOIN | The optimized 100,000-row grouped JOIN takes about 5.1 times the reference duration. Investigate bounded match coordinates and late payload acquisition while preserving complete intermediate admission, aggregate order and first error. |
| 4. Initial reads and partitioned scans | First filtered SUM, reopen and consolidated point/range observations trail the reference. The comprehensive full logical partitioned read takes approximately 5.1 to 5.7 times the reference duration. Investigate checked first-read traversal, selected-cell decoding and bounded page reuse. |
| 5. General ordering and ranking | The admitted fixed-width ordering and short ranking window have the paired improvements above. Wider or variable-width ordering and unsupported ranking shapes retain the ordinary bounded paths. Measure each additional admitted strategy and preserve the comparison schedule and SQL work contract. |

Keep the fast published-owner COUNT, repeated exact queries, SQL loading
rate and bounded residency as explicit regression controls. Use the actual
measured workloads and the same logical inputs, durable boundaries, result
oracles and host when evaluating a candidate. Retain the source identity,
raw observations, median, observed spread and telemetry before updating
the baseline. The @ref performance_results "complete paired report" contains
the analytical, scale and ranking owner matrices and measurement definitions.
The linked comprehensive campaign contains the complete broader workload
matrix.

The native resource counters describe process attribution. Their block
operation rate is a proxy; the measured million-row block-operation median
is zero for each engine. Device IOPS, physical write amplification,
whole-system energy, BLOB workloads and audited official industry benchmark
compliance require separate measurement and qualification. CPU and energy
include the stated process boundaries. Service-rate measurements from serial
samples and simultaneous client throughput each retain their own definition.

## Verification and release status {#performance_verification}

The analytical iteration passed 112 Release tests and 112 ASan/UBSan tests
on the measured native source. The integrated ThreadSanitizer profile passed
32 of 34 cases initially. The two expanded coordinate fixtures reached the
60-second timeout. After test-only refinement and bounded independent
fixture execution, both cases passed the same timeout (52.21 and 46.76 s).
All enabled native static-analysis targets and the final changed test
analysis and Debug checks passed. The source manifest used for the paired
performance measurements is unchanged by the test-only refinement.

The comprehensive baseline passed 112 Release tests, 26 targeted ASan/UBSan
tests, 34 integrated ThreadSanitizer concurrency tests and static analysis on
all enabled native targets. The protected performance gate requires macOS
build 26B131. The measured host has build 26C62, so admission to the gate
remains inconclusive. The measured local evidence and release acceptance
retain their separate statuses.
