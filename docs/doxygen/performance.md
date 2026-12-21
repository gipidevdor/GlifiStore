# Performance {#performance}

@tableofcontents

Use the @subpage performance_results "Complete performance results" to review the
latest retained measurements, the latency distributions by profile and the
links to raw observations, telemetry and reproduction commands. This page
records the 20 December 2026 comprehensive baseline and the subsequent
paired analytical and system optimizations on the same host.

## Concurrent read and durable commit iteration, 20 December 2026 {#performance_system_iteration}

This iteration compares the exact published analytical revision
`93773cc7d82d485f4101a90e3c3742e0a5db51c7` against the optimized V3 source.
All **355 independent native Release observations across 25 profiles** passed
their exact oracles. The offline validator independently recalculated 3,386
statistical summary rows. The @ref performance_results "full matrix" covers
the same fixture shapes as the comprehensive baseline, with five rotated
arms and a 17 GiB client-partitioned TEXT population. The candidate manifest
SHA-256 is `f97f29a9754d7ba726b0a83986ed6327fadd878f3c4dcdec1770b973301ad34b`.
Independent SELECT lanes retain bounded owner-scoped binding and page
evidence. The file authority permits shared read access to immutable
epochs and exclusive commit and reclamation. The native point path retains
at most eight reached, checked page images per lane, with the original
logical read debit and body checks. Durable private staging retains a
bounded 64-page tail and coalesces complete groups after prefix promotion.
The immutable resident WAL image path reuses its checked checksum.
Canonical page and WAL bytes, durable ordering and the four synchronization
boundaries remain the existing V3 contract.

### Read-only scaling, 10,000 rows

| Simultaneous clients | V3 delta before → after (op/s) | V3 consolidated before → after (op/s) | External reference (op/s) |
| ---: | ---: | ---: | ---: |
| 1 | 29,466 → 63,042 | 17,350 → 48,954 | 248,967 |
| 2 | 28,924 → 118,996 | 16,928 → 93,578 | 328,996 |
| 4 | 28,705 → 226,846 | 16,815 → 177,572 | 435,590 |
| 8 | 28,524 → 276,793 | 16,913 → 240,344 | 359,272 |

The eight-client throughput improves 9.70 times in delta and 14.21 times
in consolidated storage. Native CPU occupancy reaches 728% and 737%,
compared with 107% and 104% previously. The reference measures 614%.
The completion P99 at eight clients is 79.875 µs and 85.458 µs, compared
with the reference 85.250 µs. The prior serialized path measures 37.584 µs
and 66.167 µs respectively. Process peak RSS increases from 9.78 to
10.86 MiB and from 11.77 to 13.81 MiB. Serial throughput and saturation
latency remain separate optimization controls.

The eight-client mixed writer completion rate including checkpoint is
59.32 and 59.66 operations/s, versus 59.56 and 59.21 previously and 250.53
for the reference. This workload still queues readers behind the exclusive
durable commit. Mixed read completion P99 is 101.95 and 83.94 ms, versus
96.36 and 132.91 ms previously and the reference 123.96 µs. The result
identifies two further goals: permit safe old-epoch reads during durable
transport and reduce durable commit service time. Each native commit
completes main-file installation and durable WAL retirement. The reference
acknowledges durable WAL commits and performs its checkpoint at the end of
the mixed workload. The completion-rate denominator includes that final
checkpoint, and the per-attempt latency samples retain each engine's
actual acknowledgment boundary.

### Durable scale, 1,000,000 rows × 30 columns

| Metric | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| SQL loading (rows/s) | 349,064 → 345,336 | 349,932 → 346,701 | 311,789 |
| Commit and checkpoint | 1,057.242 → 897.484 ms | 1,017.857 → 891.159 ms | 108.266 ms |
| Durable loading before consolidation (rows/s) | 254,969 → 265,379 | 258,028 → 264,500 | 301,551 |
| All prescribed loading phases (rows/s) | 254,969 → 265,379 | 169,329 → 177,923 | 301,551 |
| Consolidation | — | 2,024.890 → 1,844.239 ms | — |
| Main-file logical extent | 354.984 → 354.984 MiB | 743.922 → 743.922 MiB | 89.723 MiB |
| Attributed writes per logical SQL byte | 5.897 → 5.894 | 12.240 → 12.232 | 0.881 |
| Process peak RSS | 13.469 → 14.656 MiB | 14.375 → 15.484 MiB | 11.859 MiB |
| First filtered SUM | 158.361 → 159.521 ms | 103.593 → 107.122 ms | 57.871 ms |
| First point lookup | 100.167 → 107.042 µs | 260.666 → 313.834 µs | 85.500 µs |
| Repeated point lookup, P50 | 2.917 → 2.292 µs | 2.625 → 2.375 µs | 20.125 µs |
| Repeated COUNT, P50 | 0.958 → 1.000 µs | 1.250 → 1.167 µs | 23.443 ms |
| Reopen | 5.430 → 5.493 ms | 3.920 → 4.377 ms | 0.995 ms |

The paired medians for durable commit and checkpoint decrease by 15.1%
and 12.4%. Complete durable delta loading improves by 4.1%, and the
consolidated load including consolidation by 5.1%. The logical file lengths
remain identical. The peak RSS increases by approximately 1.2 MiB in delta
and 1.1 MiB in consolidated storage. Cold first reads show variation and
the first consolidated point lookup remains slower. Across 1,000, 10,000
and 1,000,000 rows, the median paired ratio for first consolidated point
latency is 1.224, 1.205 and 1.187. Admission of newly reached memo images
adds a bounded checked copy and allocation on these initial requests. The
separate repeated point and COUNT measurements remain below the reference
medians. Cold allocation admission, including deferring retained page
images until varying-key reuse is established, warrants its own control.

### Analytical and mutation controls

| Metric | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Full materialized scan, 100,000 rows | 25.060 → 17.990 ms | 26.777 → 19.552 ms | 10.931 ms |
| Complete nonindexed ordering, 100,000 rows | 41.207 → 34.679 ms | 42.421 → 35.580 ms | 34.052 ms |
| Grouped JOIN, 100,000 input rows | 121.167 → 62.915 ms | 121.893 → 66.114 ms | 23.580 ms |
| Bounded three-relation JOIN | 144.833 → 117.750 µs | 223.542 → 226.125 µs | 43.917 µs |
| ROW_NUMBER, 128 rows | 102.500 → 102.958 µs | 137.542 → 134.542 µs | 120.333 µs |
| Analytical process CPU | 0.583 → 0.370 s | 0.591 → 0.387 s | 0.234 s |
| Analytical attributed energy | 0.788 → 0.511 J | 0.802 → 0.526 J | 0.324 J |
| Analytical process peak RSS | 36.797 → 36.797 MiB | 37.188 → 37.125 MiB | 26.578 MiB |
| Durable single UPDATE P99, 1,000 rows | 19.326 → 19.464 ms | 19.518 → 20.695 ms | 15.873 ms |
| Recovery elapsed, 10,000 rows | 7.689 → 7.543 ms | 7.628 → 7.658 ms | 10.628 ms |

An admitted independent BIGINT JOIN holds checked match coordinates and
borrows its completed operands until the result needs their payload. Fixed
width source frames use a checked stride. The owning identity-projection scan
transfers complete validated rows directly. Grouped JOIN latency declines by
48.1% and 45.8%, with a remaining reference ratio of 2.67 and 2.80. Complete
nonindexed ordering is within 1.8% and 4.5% of the reference. The small durable
mutation medians and upper tails vary across observations. Single UPDATE P99
increases on the consolidated layout. The complete result report retains
each operation's execution and durability phases, and all observed ratios.

### Partitioned TEXT beyond physical RAM

The paired 17 GiB workload verifies 139,264 values in 544 partitions in
each of the five arms. Each process owns, loads, closes and reopens its
partitions according to the original fixture. There is one observation per
arm at this extent, with a separate 32 MiB small-shape control.

| Metric | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Load all partitions | 134.546 → 141.232 s | 297.195 → 306.201 s | 113.573 s |
| Scan with reopen and verification | 83.018 → 85.281 s | 86.802 → 78.927 s | 16.289 s |
| CPU time, whole workload | 92.531 → 82.943 s | 164.240 → 146.463 s | 99.176 s |
| Process-attributed energy | 76.743 → 65.242 J | 133.083 → 110.907 J | 121.459 J |
| Energy per logical GiB | 4.514 → 3.838 J | 7.828 → 6.524 J | 7.145 J |
| Peak RSS | 52.734 → 55.703 MiB | 53.672 → 56.469 MiB | 46.625 MiB |
| Main-file lengths | 21.366 → 21.366 GiB | 42.666 → 42.666 GiB | 17.071 GiB |
| Attributed writes per logical byte | 5.770 → 5.766 | 10.532 → 10.523 | 2.035 |

Native typed overflow reads remove repeated page-envelope validation and
the full-page copy, keeping the checked chunk extent and original work
guard. At 32 MiB the scan decreases from 46.263 to 42.206 ms in delta and
46.258 to 42.230 ms in consolidated storage. At 17 GiB the process CPU and
energy decrease in both layouts, and the consolidated scan decreases by
9.1%. Delta scan duration increases by 2.7%, and both load durations
increase. The large-shape results are single-pair observations with no
between-process variation estimate. The remaining scan and storage gaps
remain priorities, with OS-controlled filesystem caches and separate
physical device and durability qualification.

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
COUNT and point lookup. The [analytical paired report](https://github.com/gipidevdor/GlifiStore/blob/93773cc7d82d485f4101a90e3c3742e0a5db51c7/engineering/evidence/native-v3-analytic-operators-2026-12-20/results.md)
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
fivefold stretch goal on explicitly admitted workloads. The current paired
system measurements suggest the following work order. Each proposed
improvement requires its own correctness checks, algorithmic bounds and
matched performance evidence.

| Priority | Observed gap and work to investigate |
| --- | --- |
| 1. Mixed readers and writers | Eight read-only clients reach 77% and 67% of reference throughput. Mixed writer throughput remains about 24%. Separate single-writer authority from read admission during durable transport of after-images disjoint from all retained reachable pages. Keep the published epoch fixed through acknowledgment, prove exact epoch registry and poison transitions, then extend the scope with a checked read capability. |
| 2. Commit, file space and write traffic | Million-row commit and checkpoint take approximately 8.3 and 8.2 times the reference duration. Logical file lengths reach approximately 4.0 and 8.3 times the reference. Examine a versioned redundant anchor ring and durable multi-generation redo with checked read-through and a bounded checkpoint. Preserve every acknowledged durability guarantee, recovery authority and fault outcome. Pack compressed column groups and witnesses into checked slots, and study compact dense RowId runs and scalable reclamation. |
| 3. Grouped JOIN | Explore bounded reusable signed match runs for recurring keys and terminal group folds with proven integer prefix bounds. Preserve the original intermediate caps, comparison debit, member order and first failure. |
| 4. Initial reads and partitioned scans | First filtered SUM, reopen and consolidated point/range observations still trail the reference. Use checked unary leaf visits and bounded signed predicate masks where admitted, direct dense row materialization and selected-cell decoding. Preserve the cold-owner completeness proof and per-page debit. |
| 5. General ordering and ranking | The admitted fixed-width ordering and short ranking window have the paired improvements above. Wider or variable-width ordering and unsupported ranking shapes retain the ordinary bounded paths. Measure each additional admitted strategy and preserve the comparison schedule and SQL work contract. |

Keep the fast published-owner COUNT, repeated exact queries, SQL loading
rate and bounded residency as explicit regression controls. Use the actual
measured workloads and the same logical inputs, durable boundaries, result
oracles and host when evaluating a candidate. Retain the source identity,
raw observations, median, observed spread and telemetry before updating
the baseline. The @ref performance_results "complete paired report" contains
the full system workload matrix and measurement definitions. The historical
analytical report above retains the independent ranking owner control.

The native resource counters describe process attribution. Their block
operation rate is a proxy; the measured million-row block-operation median
is zero for each engine. Device IOPS, physical write amplification,
whole-system energy, BLOB workloads and audited official industry benchmark
compliance require separate measurement and qualification. CPU and energy
include the stated process boundaries. Service-rate measurements from serial
samples and simultaneous client throughput each retain their own definition.

## Verification and release status {#performance_verification}

The system iteration passed 112 Release and 112 ASan/UBSan tests.
The complete 34-case ThreadSanitizer inventory passed across its two
selections. The final coordinate cases completed in 47.10 and 46.68 s,
and the final public database fixture passed in 44.26 s. Static analysis
initially identified a redundant local constant in the new reader fixture.
The fixture now uses the identical SQL text directly in the reader lambda,
with unchanged assertions and input. All enabled native static-analysis
targets and the Debug and race checks for the final fixture passed.
The [system evidence](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-concurrent-durable-2026-12-20/README.md)
preserves the two test revisions and the unchanged measured production
manifest.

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
