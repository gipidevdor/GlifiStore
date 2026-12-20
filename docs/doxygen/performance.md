# Performance {#performance}

@tableofcontents

Use the @subpage performance_results "Complete performance results" to review the
latest retained measurements, the latency distributions by profile and the
links to raw observations, telemetry and reproduction commands. This page
records the 20 December 2026 baseline and the optimization priorities drawn
from it.

## Accepted baseline, 20 December 2026 {#performance_baseline}

The native Release campaign `GFS-EVID-NATIVE-V3-COMPREHENSIVE-20261220` ran on
an Apple M4 arm64 host with 10 logical processors, 16 GiB RAM, macOS 27.3
(26C62), APFS and Apple Clang 21.0.0. All **213 observations across 25 profiles**
passed their exact result oracles. An independent validator verified the 202
source files, four binary identities and 4,991 rows of the statistical
summary. The measured source manifest has SHA-256
`6fd89696d2a8e706c59dd9ea2cb71380261957d16efb8247d9d0d5b13c220a07`.

The three comparable profiles use V3 delta storage, V3 explicitly consolidated
storage and an independent external SQL reference engine. The tables report
medians across independent observations. Times include the stated operation
boundaries. The load profiles report commit and checkpoint separately and
retain the explicit consolidation interval.

## Scale and persistent storage {#performance_scale}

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

## Query latency {#performance_queries}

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

## Concurrency, recovery and larger-than-RAM data {#performance_concurrency}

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

## Optimization priorities from this baseline {#performance_priorities}

The project targets parity on each reviewed comparable workload, with a
fivefold stretch goal on explicitly admitted workloads. The measured gaps
suggest the following work order. Each proposed improvement requires its
own correctness checks, algorithmic bounds and matched performance evidence.

| Priority | Observed gap and work to investigate |
| --- | --- |
| 1. Ordering and window ranking | Complete nonindexed ordering takes about 130 times the reference duration, and ROW_NUMBER takes about 3,000 times that duration. Profile ordering, ranking and output-window work, then reduce avoidable intermediate materialization and repeated traversal while preserving order and diagnostic bounds. |
| 2. Grouped JOIN | The 100,000-row grouped JOIN takes about 65 times the reference duration. Investigate bound join plan selection, grouped accumulation and intermediate row ownership. |
| 3. Concurrent readers and writers | Reference read-only throughput at eight clients is about 10.6 times delta throughput and 17.9 times consolidated throughput. Investigate file authority contention, reusable read preparation, worker admission and work distribution. Preserve one transactional authority and snapshot visibility. |
| 4. Commit, file space and write traffic | Commit and checkpoint take approximately 9.4 to 9.6 times the reference duration; logical file lengths reach approximately 4.0 and 8.3 times the reference. Profile private staging, WAL transport, main-file application and page reuse. Preserve commit ordering, recovery and checked boundaries. |
| 5. Initial reads and partitioned scans | First filtered SUM, reopen and consolidated point/range observations trail the reference; the full logical partitioned read takes approximately 5.1 to 5.7 times the reference duration. Investigate checked first-read traversal, selected-cell decoding and bounded page reuse. |

Keep the fast published-owner COUNT, repeated exact queries, SQL loading
rate and bounded residency as explicit regression controls. Use the actual
measured workloads and the same logical inputs, durable boundaries, result
oracles and host when evaluating a candidate. Retain the source identity,
raw observations, median, observed spread and telemetry before updating
the baseline. The @ref performance_results "complete comparative report"
contains the full workload matrix and measurement definitions.

The native resource counters describe process attribution. Their block
operation rate is a proxy; the measured million-row block-operation median
is zero for each engine. Device IOPS, physical write amplification,
whole-system energy, BLOB workloads and audited official industry benchmark
compliance require separate measurement and qualification. CPU and energy
include the stated process boundaries. Service-rate measurements from serial
samples and simultaneous client throughput each retain their own definition.

## Verification and release status {#performance_verification}

The baseline passed 112 Release tests, 26 targeted ASan/UBSan tests, 34
integrated ThreadSanitizer concurrency tests and static analysis on all
enabled native targets. The protected performance gate requires macOS build
26B131; the measured host has build 26C62, so admission to that gate remains
inconclusive. Local comparative evidence, formal qualification and release
acceptance retain their separate statuses.
