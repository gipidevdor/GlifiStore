# Bounded comparison with an independent reference

This opt-in C++23 tool measures the current shared SQL subset against an
independent reference library installed on the host. It implements the prior
[comparison model](../spec/models/reference-comparison.md), under the
[capacity/performance targets](../spec/capacity-performance-targets.md). It does
not establish complete feature parity, production capacity, equivalent physical
durability or a universal speed advantage.

## Build and execution

Install the development headers and library for the independent reference engine.
Enable the optional comparison in the CMake cache and build its development
executable in the normal reusable build tree. The selected library is linked only
into the comparison executables. The database engine and installed package remain
independent.
Configuration does not download the dependency. Use the dependency-specific header
and library cache entries when an explicit installation must be selected.

With `BUILD_TESTING=ON`, the `comparison` CTest label selects the small correctness
checks, including point UPDATE in memory and on disk:

```sh
ctest --test-dir build -L comparison --output-on-failure --no-tests=error
```

The executable accepts `--rows`, `--samples`, `--mode` and `--directory`.
The default memory experiment uses 1000 rows and three samples. File mode requires
an existing scratch parent. The native sanitizer CI job runs the comparison as a
correctness check; instrumented timings do not support performance claims.
Only optimized, uninstrumented samples are eligible for performance review.
Review retained compile commands, configuration and source identity before
accepting measurements; compiler indicators cannot detect every toolchain flag.

The historical standalone point and bulk comparison explicitly disables
automatic small deferred commits on its native file owner. Its native commit
indicator therefore retains the original immediate redo-retirement boundary.
The public database API defaults to bounded automatic small deferred commits
on eligible writes. The comprehensive comparison accounts for the complete
checkpoint boundary under that default through its own versioned measurements.

## Scale comparison

With the optional comparison enabled, explicitly build `glifistore_reference_scale`
in Release. The scale driver controls process order and contrasts GlifiStore with
and without consolidation and the reference engine. It records query latency,
process RSS, durability phases and exact admission outcomes. One-table and
client-partitioned layouts have separate result series.
The [scale model](../spec/models/native-reference-scale.md) defines the procedure.
After enabling the optional comparison and building the target, run one fresh
process per profile with a distinct prefix under an existing disposable
directory `$SCRATCH`. Start with a short fixture to verify the setup.

```sh
build/glifistore_reference_scale delta        durable single 1000 3 "$SCRATCH/delta"
build/glifistore_reference_scale consolidated durable single 1000 3 "$SCRATCH/consolidated"
build/glifistore_reference_scale reference    durable single 1000 3 "$SCRATCH/reference"
```

The direct probe leaves its fixture files in the chosen scratch directory.
The [historical scale campaign driver](../../engineering/evidence/native-v3-paged-reference-2026-12-13/commands.txt)
isolates and cleans up each trial and records the pairs, environment and
capacity witnesses for report generation.
Append `--paged-consolidation` to a native consolidated durable scale command
to request the opt-in fixed-width route. The record includes
`"paged_consolidation":true` for that request. The ordinary route still
handles unsupported shapes. Add `--one-worker` for a single-participant control
within that opt-in profile.

## Dense leaf construction, terminal aggregation and physical space release

The [new native campaign](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/README.md)
and [complete results](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/results.md)
separate the general layout controls from four specific workloads.

| Workload | Admitted operation | Reading the result |
| --- | --- | --- |
| Durable construction | A verified unit-stride BIGINT key and RowId stream supplies canonical private index leaves. | Compare preparation, acknowledged commit and final checkpoint at the same boundaries. The root and synchronization protocol remains in charge. |
| Compound absence after reopen | The fixed-width reader validates the full authoritative directory and every reached record on a fresh miss. | First access and later owner-bound gap reuse have different costs. A newly opened file still needs its own proof. |
| Direct grouped JOIN | A complete terminal count and sum retain the first representative pair of each admitted group. | Compare both layouts, ordinary controls and small shapes independently from projected derived JOINs. Match order and logical work remain observable. |
| Physical release after consolidation | The explicit owner protects both durable graphs under an empty redo horizon before requesting native sparse ranges. | Compare allocated blocks and unchanged logical extent separately. The prior arm checkpoints a settled fixture. Its latency measures an idle boundary and supplies no equivalent physical deallocation. |

The native storage operation has a distinct lifecycle from the external SQL
workloads. Its exact full-cell reopen oracle, retained-reader control, submitted
absent addresses, allocated blocks and process counters describe that
maintenance boundary. Persisted generation-ordered retirement, automatic
compaction and power-loss qualification remain open.

## Adaptive group admission, checked census and projected JOIN ownership

The [native qualification record](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/README.md)
and [complete 887-observation report](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/results.md)
retain 355 ordinary system measurements across 25 profiles, 524 dedicated
observations and eight additional alternating 1-GiB diagnostic observations
on the same Apple arm64 host, comparing exact native predecessor and
candidate sources. The four dedicated campaigns measure durable
concurrency, broad and narrow JOINs, reopened and retained-checkpoint compound
keys, and immutable row-page reclamation. The native source manifests, link
identities and complete exact result oracles are retained.

| Ordinary system indicator and boundary | Prior delta | Candidate delta | Prior consolidated | Candidate consolidated | External reference |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| SQL load, 1M × 30 (rows/s) | 352,527 | 352,874 | 355,434 | 349,578 | 311,406 |
| Complete durable load, 1M × 30 (rows/s), consolidation included when requested | 297,699 | 296,120 | 225,018 | 222,627 | 300,798 |
| Commit and checkpoint, 1M × 30 (ms) | 548.887 | 543.141 | 526.374 | 526.581 | 114.117 |
| Peak process RSS, 1M × 30 (MiB) | 15.047 | 15.172 | 15.703 | 15.750 | 11.844 |
| Main file extent, 1M × 30 (MiB) | 129.812 | 129.812 | 240.516 | 240.516 | 89.723 |
| Reopen, 1M × 30 (ms) | 0.385 | 0.325 | 0.395 | 0.380 | 1.017 |
| Repeated point lookup, 1M × 30 (µs) | 2.292 | 2.292 | 2.333 | 2.250 | 21.917 |
| Eight concurrent readers, 10k rows (operations/s) | 446,050 | 440,999 | 361,008 | 366,126 | 357,448 |
| Eight mixed clients, 10k rows (writes/s with checkpoint) | 181.22 | 195.84 | 185.61 | 183.55 | 251.92 |
| Eight mixed clients, 10k rows (write P95, ms) | 15.077 | 14.997 | 15.062 | 15.889 | 4.158 |

The ordinary partitioned 1-GiB consolidated load measures 5.369→7.949 s.
The [four further alternating diagnostic pairs](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/large-diagnostic-results.md)
have a median paired ratio of 0.9949 (range 0.6378–1.0064) and identical
median attributed writes. The initial result remains in the ordinary matrix
and its magnitude does not recur in the diagnostic population. The ordinary
consolidated commit cost, durable load throughput and process residency
remain behind the reference at one million rows. The dedicated simultaneous
writer results below measure a distinct concurrency shape.

| Dedicated measured boundary | Prior | Candidate | External reference |
| --- | ---: | ---: | ---: |
| 100k rows, eight concurrent writers, steady, final checkpoint included | 151.6 mutations/s | 603.5 mutations/s | 235.5 mutations/s |
| 100k rows, eight writers, independent membership edits, final checkpoint included | 118.5 mutations/s | 276.2 mutations/s | 202.8 mutations/s |
| 100k rows, broad projected JOIN, warm delta | 83.103 ms | 45.246 ms | 30.430 ms |
| 100k rows, broad projected JOIN, warm consolidated | 91.369 ms | 50.529 ms | 30.430 ms |
| 1M rows, first reopened compound UPDATE preparation | 475.179 ms | 72.782 ms | — |
| 1M rows, rolled-back compound checkpoint admission | 474.388 ms | 70.922 ms | — |
| 999,999 × 30 rows, cold reclaim and checkpoint | 399.392 ms | 101.761 ms | — |
| 999,999 × 30 rows, changed-table reclaim and checkpoint | 375.237 ms | 44.783 ms | — |

The [240-observation writer campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/adaptive-group-results.md)
includes individual and explicit group modes on the candidate as controls,
one to eight simultaneous clients, and exact reopened relations. Eight
steady clients resolve 32 bounded mutations in four main mutation
generations without conflicts. Single-writer automatic/individual paired
throughput ratios at 10k and 100k rows are 0.984 and 0.978, and the 100k
single-writer stale commit P99 increases 18.6% against the previous ordinary
default. The prospective registration may spend the existing bounded
collection interval.

The [180-observation JOIN campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/join-pipeline-results.md)
retains four query shapes through 100k source rows, including narrow windows
and direct projection controls. At 100k the broad shape's process-attributed
writes fall from 105.313 to 49.094 MiB over eight calls in both layouts.
Peak process RSS falls from 18.516/18.719 to 17.984/18.328 MiB (delta/consolidated).
The reference measures 20.391 MiB and retains its lower broad latency.

The [compound reopen](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-results.md)
and [retained-checkpoint control](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-results.md)
retain 72 observations through one million rows. The cold missing-pair query
still takes approximately 57.5 ms, versus 5.7 µs in the reference. The
retained million-row UPDATE preparation remains approximately 97 µs, while
the retained DELETE durable latency increases from 11.733 to 12.857 ms.
The million-row retained-checkpoint RSS is 14.375 MiB against 14.344 MiB
previously and attributed writes remain 219.711 MiB.

The [24 reclamation observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-results.md)
and [eight small diagnostic observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-small-results.md)
verify canonical final native bytes, pinned-reader rejection and exact credit
selection. At 999,999 rows the cold maintenance peak RSS grows from 10.36 to
11.75 MiB and the changed-table phase from 11.73 to 13.16 MiB. The repeated
128-row diagnostic has a paired median cold latency ratio of 1.124 and
identical attributed writes. These storage operations compare exact native
sources under their checkpoint contract.

The dedicated timings retain their own setup, durable checkpoint, query and
process RSS boundaries. The [reproduction script](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/reproduction-measurements.sh)
checks the exact source inventories before linking fresh probes and records
new identities for reproduction. The protected host requirement remains a
separate qualification boundary.

The ordinary delta grouped JOIN control regresses at every scale. The 1k median changes 125.584→166.250 µs (paired ratio 1.324), 10k 2.647→3.054 ms (1.155), and 100k 20.279→24.105 ms (1.189, range 1.152–1.210) versus 23.534 ms for the reference. The 100k consolidated median is 22.259 ms versus 22.128 before. At 100k the complete delta analytical profile has identical attributed writes and a paired user CPU ratio of 1.058. The base-table grouped JOIN is distinct from the derived broad JOIN transfer. The cause of the recurring delta regression remains open. Ordinary mixed read P99 rises 333.125→363.625 µs in delta and 458.542→519.541 in consolidated (paired ratios 1.099/1.133). The 1k missing TEXT point P99 changes 2.791→6.250 µs and 2.417→5.583 µs, versus 7.958 µs for the reference. The full report preserves all other controls.

## Automatic bounded redo, compound preparation and typed ranges

The [preceding native qualification record](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/README.md) and [full 759-observation report](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/results.md) combine the 25-profile ordinary system matrix, automatic and explicit small redo controls, reopened and retained-checkpoint compound-key mutations through one million rows, checked typed range and JOIN probes, and eight alternating 1-GiB diagnostic observations. Complete durable retirement, acknowledgement, cold proof acquisition, warm query execution, process RSS and file extent retain distinct boundaries. The versioned concurrent benchmark contracts bind the previous immediate and current explicit checkpoint observations to their measured source. The pinned host build remains a separate protected performance admission requirement.

## Consuming bulk COW, structural erasure and projected ranges

The [preceding native qualification record](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/README.md) and [full 765-observation report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/results.md) retain the 25-profile ordinary system matrix, bulk controls through one million rows by thirty columns, mixed primary erasure histories, reopened and canonical compound-index profiles, projected JOIN ranges and a repeated 1-GiB diagnostic. Each comparison retains its exact source, environment, operation boundary and independent oracle. The pinned host build remains a separate protected performance admission requirement.

## Bounded predicates, pair-index reuse and deferred retirement

The [preceding native qualification record](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/README.md) and [full 621-observation report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/results.md) retain the 25-profile ordinary matrix, dedicated bulk, primary predicate, pair-index and JOIN campaigns and four additional paired large-data diagnostics. The tested host and exact prior and candidate sources are recorded. The protected performance gate remains inconclusive; the ordinary and optional profiles retain separate measurement boundaries.


## Comprehensive native indicators

The opt-in comparison also builds the serial workload, concurrent-client and
partitioned large-value probes. See the [campaign model](../spec/models/native-reference-campaign.md)
for the exact boundaries, validation and resource admission. Run the independent
comparison profiles in a native Release configuration and keep other benchmark
and build jobs quiescent during the measurements.

```sh
cmake --build build --parallel 3 --target glifistore_reference_scale \
  glifistore_reference_workloads glifistore_reference_concurrency glifistore_reference_large
python3 -B engineering/reference_campaign.py --build build --scratch "$SCRATCH" \
  --output "$OUTPUT" --mode smoke
python3 -B engineering/validate_reference_campaign.py "$OUTPUT" --build build
python3 -B engineering/reference_campaign_report.py "$OUTPUT"
```

Use a new output directory and `--mode full` for the larger fixed matrix. To
exercise a logical working set above host RAM, set `--large-mib` to an admitted
multiple of 32 greater than the capacity in MiB. For example, 17,408 MiB on a
16 GiB host, if the required scratch headroom is available. The partitioned
population scans and checks every TEXT byte with bounded client residency.
It is a client-partitioned dataset, with every owner created and closed separately.

The suite covers batched loading through one million rows and thirty columns,
point and range queries, aggregate and nonindexed full scans and ordering,
grouped and multi-relation JOINs, window ranking, durable single and batched
INSERT/UPDATE/DELETE, variable-width TEXT, concurrent read and mixed workloads,
and verified reopen after abrupt process loss. Raw samples are retained for
empirical latency percentiles when the population is sufficient. The process
telemetry provides CPU time, attributed disk bytes and block operations, page
faults, context switches, resident memory and available energy attribution.
These are process counters; complete device IOPS, device write amplification,
system energy and physical power-loss qualification require separate instrumentation.
The concurrency and recovery profiles state their checkpoint and ownership
boundaries explicitly. The standard workload families use common admitted SQL;
they do not produce audited official industry benchmark scores.

### Native observations, 20 December 2026

The [historical comprehensive campaign](../../engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/README.md)
contains 213 accepted observations, 25 complete matched profiles and 4,991
independently verified summary rows. The [full report](https://github.com/gipidevdor/GlifiStore/blob/93773cc7d82d485f4101a90e3c3742e0a5db51c7/engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/results.md)
includes the empirical latency distributions, throughput, CPU and energy
attribution, disk bytes and block operations, peak RSS, file extent, and
exact result and configuration witnesses. The native source measurement
uses Apple M4 with 16 GiB RAM and the same 26C62 macOS build as the prior
campaign. The reference checkpoint and explicit consolidation remain
separate timed phases.

| Indicator and measured boundary | V3 delta | V3 consolidated | External reference |
| --- | ---: | ---: | ---: |
| Load, 1,000,000 × 30 | 2.851 s | 2.853 s | 3.212 s |
| Commit and checkpoint, 1,000,000 × 30 | 1.047 s | 1.064 s | 0.111 s |
| Complete durable load, consolidation included when requested | 256,304 rows/s | 167,456 rows/s | 300,919 rows/s |
| First COUNT on published owner, 1,000,000 × 30 | 115.58 µs | 122.33 µs | 24.370 ms |
| UPDATE P99, 1,000 rows, 100 durable samples per process | 23.825 ms | 22.769 ms | 15.957 ms |
| Full materialized scan, 100,000 rows | 24.732 ms | 26.371 ms | 10.676 ms |
| Complete nonindexed ordering, 100,000 rows | 4.394 s | 4.404 s | 33.945 ms |
| Grouped JOIN, 100,000 rows | 1.546 s | 1.544 s | 23.787 ms |
| Window rank, 100,000 input rows, 128 rows emitted | 382.06 ms | 386.99 ms | 125.58 µs |
| Read-only throughput, eight clients with 10,000 rows | 28,516 op/s | 16,912 op/s | 302,558 op/s |
| Mixed writer throughput, eight clients, final checkpoint included | 61.75 op/s | 61.11 op/s | 250.12 op/s |
| Recovery parent elapsed, 10,000 rows | 7.457 ms | 7.328 ms | 9.636 ms |
| 17 GiB logical TEXT, partitioned, scan with reopen and verification | 82.892 s | 91.407 s | 16.110 s |
| 17 GiB logical TEXT, process peak RSS | 55.98 MiB | 82.23 MiB | 46.58 MiB |
| 17 GiB logical TEXT, main file lengths | 21.366 GiB | 42.666 GiB | 17.071 GiB |

The larger-than-RAM fixture consists of 544 independent partition files and
139,264 verified text values. The one independent observation per profile
establishes the admitted logical extent and local process residency, with
no between-process variability estimate. It is a client-partitioned
population. The reference leaves a WAL for the process-exit recovery trial;
native commit has already retired its WAL. Both verify the committed value
and absence of the uncommitted sentinel. The experiment addresses process
loss; device-level fault and power-loss behavior remain separate.

The broadened matrix exposes general ordering, window ranking, grouped
JOIN and access concurrency as substantial measured performance gaps in
addition to persistent extent and commit cost. Process-attributed bytes
written per logical SQL payload byte at a million rows are 5.897, 12.240
and 0.881 respectively; total process-attributed energy is 5.487, 7.366
and 6.692 J. These observations distinguish OS-attributed accounting from
device-level I/O and whole-system energy. The pinned protected gate remains
inconclusive on the changed macOS build.

### Paired analytical optimization

Build the immediate predecessor in a clean detached checkout and the candidate
in its own Release build tree using the same native compiler configuration and
reference library. The paired driver retains the preceding analytical workloads
and five durable scale shapes through 1,000,000 rows and 30 columns. It rotates
the prior and candidate V3 delta and consolidated arms with the independent
reference arm, verifies each completed observation, and settles its scratch
fixture before starting the next one.

```sh
python3 -B engineering/paired_reference_iteration.py \
  --prior-source "$PRIOR_SOURCE" --prior-build "$PRIOR_BUILD" \
  --candidate-build "$CANDIDATE_BUILD" --scratch "$SCRATCH" --output "$OUTPUT"
python3 -B engineering/validate_paired_reference_iteration.py "$OUTPUT" \
  --prior-source "$PRIOR_SOURCE"
python3 -B engineering/paired_reference_iteration_report.py "$OUTPUT"
```

The [paired campaign model](../spec/models/native-reference-campaign.md#paired-analytical-optimization-qualification)
defines the exact workload, source, resource and result checks. The measured
strategies use a [bounded fixed-width ordering carrier](../spec/models/v3-paged-statement-results.md#bounded-resident-fixed-width-ordering),
[checked primary-key interval ranking](../spec/models/v3-paged-ranking-range.md)
and [repeated group-key membership](../spec/models/v3-paged-grouping.md#repeated-signed-key-membership),
with [bounded indexed relational transfers](../spec/models/v3-private-sql-rows.md#indexed-relational-transfer).

The campaign's [complete paired results](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-analytic-operators-2026-12-20/results.md)
contain 130 exact process observations across eight matched profiles and a
separate 36-process ranking owner control with 180 verified queries. The
100,000-row analytical delta medians for ordering, grouped JOIN and ranking
decrease from 4,410.951 ms, 1,538.169 ms and 381.276 ms to 41.239 ms,
121.159 ms and 0.102 ms respectively. The reference medians are 33.724 ms,
23.734 ms and 0.128 ms. Results after consolidation are measured separately.
The first ranking call after reopening decreases to 8.678 ms in delta and
11.504 ms in consolidated storage. The million-row scale controls retain
the exact fixture, result checks, and durability settings. The report
includes the smaller controls and the variation in measured short calls.

### Paired system qualification

The system driver rotates the same five arms across the complete comprehensive
matrix. The prior checkout must be clean and the two native Release builds
must use matching build configuration and linked dependencies. The driver
checks each record against the same admitted fixture and result oracle,
retains the independent process observations and recomputes their comparable
latency, throughput and resource indicators. The offline replay also checks
the retained command coordinates, source manifests and measured identities.
See the [paired system model](../spec/models/native-reference-campaign.md#paired-system-qualification).

```sh
python3 -B engineering/paired_system_campaign.py run \
  --prior-source "$PRIOR_SOURCE" --prior-build "$PRIOR_BUILD" \
  --candidate-build "$CANDIDATE_BUILD" --scratch "$SCRATCH" \
  --output "$OUTPUT" --mode full --large-mib 17408
python3 -B engineering/paired_system_campaign.py verify "$OUTPUT" \
  --prior-source "$PRIOR_SOURCE"
python3 -B engineering/paired_system_report.py "$OUTPUT"
```

The smoke mode controls the eight workload families with short fixtures.
The full mode includes each admitted combination of row count, width,
client count and large-value working set. Run other builds and tests outside
the measurement interval. Keep the workload's required scratch headroom
available for each independent process and its validation.

The reader strategy admits independent [bounded SELECT cache lanes](../spec/models/v3-concurrent-select.md)
under shared file authority. The commit strategy retains a bounded
[private staging tail](../spec/models/v3-private-commit-staging.md) and
reuses the [checked frame checksum](../spec/models/v3-bulk-commit-transfer.md)
for immutable resident images. Both preserve the existing durable commit
ordering. The new comparison also exercises the compact JOIN carrier,
owning result transfer and typed overflow reads documented in the
[JOIN](../spec/models/v3-paged-joins.md), [statement result](../spec/models/v3-paged-statement-results.md)
and [overflow](../spec/models/v3-overflow-leaf.md) models.

The [historical system campaign](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/README.md)
contains 355 accepted observations and 3,386 independently recalculated
summary rows across all 25 profiles. The
[complete results](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/results.md)
retain the latency, throughput, scaling, file residency, CPU and attributed
I/O and energy measurements. At eight readers, delta throughput increases
from 28,524 to 276,793 operations/s and consolidated throughput from
16,913 to 240,344 operations/s. The reference measures 359,272 operations/s.
Million-row × 30-column commit and checkpoint decrease to 897 and 891 ms,
compared with 108 ms for the reference. The mixed writer rate remains
about 59–60 operations/s with the final checkpoint included, against 251
for the reference. The 17 GiB population passes every result oracle. Its
delta scan duration increases in the single pair, while consolidated scan
duration and both layouts' process CPU and energy decrease. Release and
ASan/UBSan each pass 112 cases, and all 34 integrated race-profile cases
and enabled native static-analysis targets pass. The local protected gate
remains inconclusive on macOS build 26C62.

### Compact V3 and durable read overlap, 21 December 2026

The [new paired native campaign (immutable Git archive)](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/README.md)
compares `30ca77d2ab483967a78c1526266ab0fe849c64bd` with the compact V3
candidate. All 355 observations across 25 profiles passed their exact
oracles; 3,386 statistical rows were independently recalculated. The
[complete report (immutable Git archive)](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/results.md)
retains the input coordinates, source and binary identities, matched
statistics, resource counters, commands and observed spreads.

The [writer/file admission split](../spec/models/v3-durable-read-overlap.md)
permits pinned readers during eligible durable transport, maintaining the
existing four synchronization boundaries. Mixed eight-client read P99 drops
from 91.750 to 0.393 ms in delta and from 67.618 to 0.635 ms in consolidated
storage. The corresponding reference is 0.134 ms. Writer service including
checkpoint remains approximately 61 operations/s, compared with 248 for
the reference. Read-only throughput rises to 304,907 and 275,203 operations/s.

[Compact BIGINT rows](../spec/models/v3-compact-bigint-rows.md),
[compact row directories](../spec/models/v3-compact-row-directory.md) and
[packed column-segment pages](../spec/models/v3-durable-column-segments.md)
reduce million-row × 30-column main-file length from 354.984 to 193.188 MiB
in delta and from 743.922 to 323.125 MiB in consolidated storage. Commit and
checkpoint decline to 666 and 670 ms from 903 and 913 ms. The reference
uses 89.723 MiB and 108 ms. Grouped JOIN at 100,000 rows improves to 28.266
and 30.355 ms against 23.701 ms. Complete nonindexed ordering takes 23.437
and 25.452 ms against 33.856 ms. Initial and recurrent query costs retain
separate boundaries, including the observed increases in reopen and warm
point latency.

The full comparison uses `--large-mib 1024` for its 1 GiB partitioned TEXT
control, with a separate 32 MiB profile. The [historical system campaign](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/results.md)
preserves the independent 17 GiB dataset. At 1 GiB the single delta scan
pair takes 1.633 s after 1.280 s, and the consolidated pair takes 1.834 s
after 1.868 s. These individual measurements do not establish a repeated
latency distribution. All large-value result checks pass. The local
protected gate remains inconclusive on macOS build 26C62.

### Deferred home checkpoints, independent exact-hit groups, mixed placement and pair indexes, 23 December 2026

The [accepted qualification record](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/README.md)
contains 606 native timings on Apple M4 arm64, macOS 27.3.1 build 26C91.
The paired predecessor is `44b885394fc28fb303d2b00d9f654b9938e2e2eb` and
the measured candidate manifest is
`86ff91fc93eede87fb14e508849500ccdbb99b86996bfc824f88c236402b5d9f`.
The [complete report](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/results.md)
contains 355 ordinary system measurements over 25 profiles and
200 dedicated multi-table writer, 24 mixed-coordinate consolidation and
27 physical pair-index observations with exact independent oracles.

| Ordinary profile | V3 delta candidate | V3 consolidated candidate | External reference |
| --- | ---: | ---: | ---: |
| 8 readers (op/s) | 447,813 | 362,569 | 363,048 |
| 8 mixed clients, writer (op/s) | 91.28 | 92.61 | 250.23 |
| 100k analytical grouped JOIN P50 (ms) | 19.586 | 22.363 | 23.627 |
| 100k analytical three-table JOIN P50 (µs) | 85.917 | 120.583 | 48.250 |
| 1M × 30 SQL load (rows/s) | 357,604 | 357,346 | 313,204 |
| 1M × 30 commit + checkpoint (ms) | 577.641 | 594.486 | 114.163 |
| 1M × 30 main file (MiB) | 129.812 | 240.500 | 89.723 |
| 1M × 30 peak RSS (MiB) | 15.000 | 15.594 | 11.891 |
| 1M × 30 reopen (ms) | 0.374 | 0.330 | 0.952 |
| 1M × 30 warm point P50 (µs) | 2.250 | 2.209 | 21.459 |

The ordinary matrix uses the default synchronous durable settings.
The optional group-deferred result has a separate measurement boundary,
with acknowledgement and explicit home checkpoint both recorded.

| Two tables, 100k rows/table | Prior group+COW UPDATE/s complete | Candidate group+COW | Optional group-deferred | External reference |
| --- | ---: | ---: | ---: | ---: |
| 8 writers, steady | 76.49 | 328.06 | 377.98 | 248.72 |
| 8 writers, membership changed | 65.95 | 170.86 | 240.38 | 204.08 |
| 1 writer, steady | 75.82 | 77.45 | 139.74 | 236.97 |
| 1 writer, membership changed | 27.82 | 27.14 | 52.62 | 85.92 |

The [two-table campaign](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-results.md)
settles the same 32 independent exact UPDATEs, with independent
insert/delete membership changes included in the stale scenario.
The eight-participant candidate uses four UPDATE publications. The
stale candidate observes zero UPDATE conflicts, compared with 32 in the
preceding arm.
At 100k steady, deferred mode has a median 410.87 UPDATE/s through
acknowledgement, 377.98 through final checkpoint and 144 KiB of redo
pending before the 6.790 ms checkpoint. Peak RSS is 15.00 MiB against
9.97 MiB in the reference. Reference transaction preparation occurs
inside its serialized submission boundary.

The [mixed-coordinate consolidation campaign](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-results.md)
compares the two revisions with explicitly enabled prepared consolidation
and ordinary durability. At one million rows × eight columns, the second
consolidation after a 32-row append takes 247.518 ms versus 1,350.034 ms,
retains all 558 clean groups and every row version, adds 11 pages versus
4,838 and writes 0.238 MiB versus 302.516 attributed to the process.
Peak RSS increases from 14.672 to 17.031 MiB. The geometry-crossing
7,199-row control completely rebuilds the segment with 43 added pages
in both revisions. The append cost precedes the measured interval.

The [physical two-BIGINT pair-index campaign](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-results.md)
covers 1k, 10k and 100k rows, with complete ordered final-cell verification
and separate hit, miss, load, UPDATE, DELETE and durability boundaries.
At 100k the successful tuple lookup falls from 37.069 ms to 27.417 µs
against 7.000 µs, while the miss takes 12.608 ms against 0.0056 ms.
The loaded index increases main extent from 5.797 to 8.500 MiB versus
2.875 MiB for the reference. Key-changing UPDATE preparation rises from
83.816 to 112.527 ms against 0.0203 ms. Peak RSS rises from 13.984
to 14.141 MiB versus 9.500 MiB.

Remaining cost controls include first filtered SUM, ordinary mixed read
tails and commit/checkpoint, analytical RSS, lookup absence, incremental
composite mutation and the 1 GiB single-pair consolidated load regression
from 4.896 to 7.323 s against 6.730 s. General predicate and absence
validation, independently maintained checkpoint/retirement policies,
mixed mutation placement and secondary or broader composite indexes
retain separate admission obligations. The protected host gate remains
inconclusive because the recorded build 26C91 differs from 26B131.

### Checked catalog census, counted rank, packed JOIN and reachability, 23 December 2026

The [accepted native campaign](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/README.md)
records 715 independently verified observations. The standard system
matrix contributes 355 observations across 25 profiles; dedicated
profiles contribute 100 cold writer, 40 incremental reclamation, 175
packed JOIN and 45 counted directory observations. The exact I/O witnesses
are separate from timing. The [complete report](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/results.md)
retains medians, paired spreads, native process counters and reference
boundaries. It identifies the source checkpoint, actual measured manifest,
final verification manifest and matched probe binary digests.

The 100k eight-writer group+COW scenario reaches 544.31 op/s against
249.77, with first preparation at 20.378 ms. On fragmented one-million-row
tables, four bounded rank-based interval updates with a commit and
checkpoint per statement take 45.922 ms against 48.013. The independent
ordinary system matrix, including 1M by 30 cells and both physical layouts,
preserves the remaining mixed-writer and durable checkpoint gaps. The
protected host gate remains inconclusive on build 26C91.

### COW intent, exact-hit group commit and incremental column groups, 22 December 2026

The [new paired campaign](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/README.md)
compares local verified baseline `09592a75dd59c50775326f46dcb464c738d22ab7`
with exact candidate manifest `da3cdf1ccfbd8d971d18f527feebce987d036712011324c390633d81e0cb7633`.
The [complete report](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/results.md)
retains 355 ordinary system measurements and 575 dedicated observations.
Ordinary 1M × 30 SQL load reaches 350,160 and 347,821 rows/s in delta and
consolidated mode against 311,431. Ordinary commit/checkpoint takes 587.39
and 582.16 ms against 108.59 ms. Warm point lookup reaches 2.333 and 2.208 µs
against 22.500 µs. Peak RSS is 15.23 and 15.59 MiB against 11.88 MiB.
Main extent remains 129.80 and 240.47 MiB against 89.72 MiB. The ordinary
eight-reader throughput is 444,915 and 365,761 op/s against 357,139, while
mixed writer service is 86.14 and 94.54 op/s against 323.37. The protected
host qualification remains inconclusive on build 26C91.

The metadata-only fresh-tail COW witness keeps the exact main write request
extent and reduces requested WAL bytes from 187,231,848 to 160 in the separate
1M × 30 bulk fixture. Timed commit/checkpoint in that fixture moves from
656.149 to 577.346 ms versus 152.791 ms; total durable load moves from
3.527 to 3.429 s versus 3.463 s. Ordinary candidate attributed commit writes
move from 573.739 MB to 386.507 MB. This optional mode has its own recovery
contract and admitted geometry.

In the separate 10k eight-client exact-hit group fixture, 64 writes publish
eight physical generations, with group+COW throughput 336.08 op/s after
72.22 ordinary against 237.74. At 100k throughput improves from 39.92 to
69.50 against 245.79; the submission P50 falls from 50.013 to 11.749 ms
against 17.881 ms. Initial private writer checkpoint verification at 100k
remains a significant cold cost. Attributed writes decline from 9.961 MB to
1.999 MB against 1.905 MB in that fixture.

The incremental-column campaign verifies every reopened value on 1M × 8
and retains all existing record versions. With one updated group and 32
bounded appended rows, the second consolidation takes 111.902 ms after
304.425 ms; newly emitted pages decline from 4,280 to 18, attributed writes
from 281.620 MB to 0.586 MB and peak RSS stays near 17.4 MiB. The compound
JOIN campaign improves 20k × 20k USING to 29.400 and 30.542 ms against
28.334 ms and NATURAL to 16.937 and 18.132 ms against 20.886 ms. The
ordinary 100k three-table JOIN remains slower and higher-memory analytical
profiles retain material gaps.

### Durable publication, row versions and typed relational execution, 22 December 2026

The [historical paired campaign](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/README.md)
compares public revision `b8a1b470f6a4288131d9521fc84cdfb6b6864d5b`
with exact candidate manifest `cad0479de3be8c8f68fb798027a8ddf314024215370670ebfb8c35d2357d5cec`.
The [complete report](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/results.md)
includes 355 ordinary system observations across 25 profiles and separate
dedicated measurements. At 1,000,000 rows × 30 BIGINT columns, loading
reaches 348,206 and 351,519 rows/s in delta and consolidated mode against
311,477 for the reference. Ordinary commit and checkpoint take 572.14 and
556.25 ms against 113.25 ms. Peak RSS is 15.06 and 15.58 MiB against
11.97 MiB. Main-file extent is 129.80 and 240.47 MiB against 89.72 MiB.
The consolidated extent declines from 259.73 MiB. Warm point latency
changes from 2.209 and 2.292 µs to 2.792 and 2.708 µs, while the reference
requires 20.833 µs. At 100,000 rows grouped JOIN improves from 24.36 and
26.41 ms to 20.22 and 22.44 ms, ahead of the reference's 23.49 ms.
The eight-reader throughput is 462,050 and 371,230 op/s against 351,281.
The eight-participant mixed writer reaches 88.26 and 85.05 op/s against
246.10. The protected gate remains inconclusive on host build 26C91.

The optional installed-prefix and sealed-tail policies keep their own
measured boundaries. The native protocol witness verifies every SQL cell
and records requested WAL transfer falling from 187,231,848 bytes to
208 bytes for the admitted million-row fresh tail, with two additional
synchronization requests and the same requested main and private bytes.
This observation is independent of the attributed process I/O and timing.

### Bound execution, sparse write sets and contiguous TEXT overflow, 22 December 2026

The [paired native campaign](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/README.md)
compares the prior manifest `7e996cf1d037825ef6c1045fb31673bd5136d343c6686d86b61848047cee7e53`
with candidate manifest `16a3ad757d4fa6e44a8495631c8d363f628a4f9fdf2c2cc4ef389b0fa3e1930c`.
The baseline revision is `6067da5dc5d98fa567c17321aae67f415b98cbb9`.
The offline validator accepted 355 native Release observations across 25
profiles and recalculated 3,386 statistics. Both arms use Apple M4 with
16 GiB RAM and macOS 27.3.1 (26C91). The
[complete report](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/results.md)
retains the fixed workload boundaries, matched ratios, arm medians,
observed spread and reproduction.

The [bounded private keyed write set](../spec/models/v3-sparse-transaction-write-set.md)
keeps exact stable RowId edits against a verified owner. A fixed-work
point or primary range UPDATE has the original ordered evaluation and
logical work outcomes, including gapped RowIds. Up to 64 unchanged-key
replacements share one physical directory path-copy batch. At 100,000
rows the preparation median falls from 43.673–44.176 ms to 76.875–81.625 µs
for single UPDATE, and from 60.321–61.442 ms to 623.750–629.708 µs for batch
UPDATE. Its measurement includes checked SQL preparation in the explicit
transaction. The following table separates this phase from complete
durable mutation time.

| Indicator, 100,000 rows and three attempts per process | V3 delta | V3 consolidated | External reference |
| --- | ---: | ---: | ---: |
| Single UPDATE execute P50 | 76.875 µs | 81.625 µs | 7.917 µs |
| Single UPDATE total P50 | 11.665 ms | 12.258 ms | 11.931 ms |
| Single INSERT total P50 | 11.599 ms | 11.327 ms | 12.002 ms |
| Single DELETE total P50 | 10.938 ms | 10.912 ms | 11.965 ms |
| Batch UPDATE execute P50 | 623.750 µs | 629.708 µs | 34.083 µs |
| Batch UPDATE total P50 | 14.127 ms | 13.357 ms | 11.953 ms |
| Batch INSERT total P50 | 101.088 ms | 100.034 ms | 11.919 ms |
| Batch DELETE total P50 | 112.762 ms | 114.802 ms | 12.002 ms |
| Process attributed writes | 167.719 MiB | 195.180 MiB | 0.477 MiB |
| Process peak RSS | 25.672 MiB | 25.859 MiB | 23.594 MiB |

Batch INSERT preparation improves to about 226 µs, while its ordinary
full-replacement commit nearly doubles to about 100 ms. Its total
regresses, and batch DELETE remains substantially slower than reference.
At 1,000 rows batch UPDATE total also regresses, while the six single
mutation P99 medians are below reference and process attributed writes
decline by roughly 18%. At 10,000 rows all three single mutation total
medians are below reference in both layouts.

The [typed scalar binding](../spec/models/borrowed-select-input.md#execution-private-bound-scalar-roots),
[fused row scan](../spec/models/v3-paged-ordered-and-aggregate-select.md#fused-native-row-filter-and-direct-projection)
and [resident signed join runs](../spec/models/relational-joins.md#resident-signed-run-lookup)
retain the original work and result ownership contracts. In the 10,000-row
three-relation JOIN the total duration reaches 57.271 and 80.250 µs against
20.562 µs for reference, with matched duration ratios 0.946 and 0.939.
At 100,000 rows grouped JOIN is near reference, ordering and ranking are
faster in both layouts, and analytical RSS remains around 37 MiB against
26.516 MiB. Other analytical controls change little.

[Contiguous overflow](../adr/0079-v3-contiguous-text-overflow.md) removes
128 MiB of logical main-file extent from each 1 GiB partitioned TEXT
layout. The measured scans with reopen and verification are 0.406 and
0.397 s against 0.416 s for reference. This profile retains one observation
per arm across 32 independent 32 MiB partitions; timing variations require
additional pairs. At 10,000 inline TEXT rows, point misses are around
1.6 µs against 4.5 µs for reference. Hits, range and predicates remain
above reference.

At one million rows and 30 columns, SQL loading reaches 347,592 and
348,345 rows/s versus 312,870. Commit/checkpoint remains about 595 ms
against 113.055 ms, and main extent remains 129.797 and 259.734 MiB versus
89.723 MiB. Eight-reader throughput remains 447,699 and 360,503 op/s
against 356,349. Mixed writer throughput including checkpoint remains
88.01 and 84.34 op/s against 252.03. Complete durable batch publication,
writer latency, mixed read tails, additional JOIN shapes and TEXT/initial
scan costs remain priorities.

### Compact redo, typed primary nodes and checked source reuse, 22 December 2026

The [paired native campaign](../../engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/README.md)
compares the exact alternating-placement baseline at revision
`d973c77872e37b33c91cf4a1df7c26ce1989d955`. The final candidate manifest is
`7e996cf1d037825ef6c1045fb31673bd5136d343c6686d86b61848047cee7e53`.
The offline validator accepted 355 native Release observations across 25
profiles and recalculated 3,386 statistical rows. The [complete report](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/results.md)
retains matched ratios, arm medians, observed spread and reproduction.

[Compact resident redo](../adr/0078-v3-compact-resident-wal.md) reduces the
consecutive stored WAL extent for already admitted small resident plans,
retaining the complete logical after-images, frame quota and ordinary
synchronization and recovery authority. Mixed attributed writes decline
from 7.625 to 4.625 MiB in both layouts, and the 1,000-row CRUD control
falls from about 229.5 to 156.1 MiB. Mixed writer throughput including
checkpoint declines to 84.02 and 82.76 op/s from 91.26 and 84.31, versus
247.88 op/s for reference; mixed write P95 increases. All six single
mutation P99 arm medians remain below reference, while their P50 remain
above. Large staged plans retain full framing and the million-row
commit/checkpoint remains about 5.2 times the reference duration.

[Checked primary-index node reuse](../spec/models/v3-paged-table-read.md#checked-inline-primary-index-node-reuse)
retains up to four fully checked inline nodes under a qualified binding
and epoch with their original page requests. The leaf coordinate and
direct typed encoder controls retain exact native scalar and byte oracles.
Eight-reader throughput reaches 451,205 and 363,965 op/s versus 369,614
op/s for reference, with matched ratios 1.402 and 1.314. Mixed read tails
improve yet remain above reference. Read-only RSS grows about 4–5% between
paired medians.

The [borrowed multi-TEXT predicate](../spec/models/v3-row-values.md#invariants-and-refinement)
checks the complete inline stream and its original decoded-byte allowance
before lending the selected field. At 10,000 rows, point misses reach
1.625 µs versus 4.604 µs for reference, ordered range about 41 µs versus
18.104 µs, nonindexed equality 0.951 ms versus 0.502 ms and LIKE about
1.695 ms versus 0.968 ms. The latter two improve approximately 3× and 2×
from their immediate prior arm. Main extents are unchanged on the 1 GiB
partitioned single pair; delta load reaches 4.681 s versus 6.789 s for
reference, and consolidated reaches 8.370 s. The two scans with reopen
and verification reach 0.441 and 0.418 s versus 0.389 s.

[Complete bounded dense source reuse](../spec/models/v3-paged-joins.md#native-metadata-and-projected-row-ownership)
retains exact cells, RowIds and original page debit under the same owner.
The 10,000-row three-relation JOIN reaches 56.729 and 86.355 µs versus
20.688 µs for reference, with matched duration ratios 0.777 and 0.598.
Grouping changes little. At 100,000 rows delta analytical peak RSS rises
from 28.375 to 37.016 MiB with retained spread and unresolved cause.
The remaining priorities include durable writer latency, mixed tails,
TEXT hit/range/predicates, general JOIN and initial reads/residency.
The protected admission remains inconclusive on host build 26C91, which
differs from the protected configuration 26B131.

### Alternating commits, retained placement and relative row slots, 22 December 2026

The [paired native campaign](../../engineering/evidence/native-v3-alternating-placement-2026-12-22/README.md)
compares the exact narrow-row baseline at local archive revision
`d31846e04f5f00fac4b13ddeea11de848f3f4338`. The final rerun on candidate
manifest `94992fe0b7588f79dbf2e74657d648c0ed4060dcc0ef48d5aad50609e271bf34`
completed 355 independent observations across 25 profiles; the validator
recalculated 3,386 statistics. An earlier oracle-valid run's timing and
resource observations were excluded when an independent workspace build
overlapped measurement. The [complete report](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/results.md)
retains the final paired observations and exact reproduction evidence.

[Alternating anchor installation](../adr/0075-v3-alternating-durable-anchors.md)
requires three ordinary full file synchronizations while retaining exact
complete WAL recovery authority, predecessor binding and dual recovery
repair. At 10,000 rows with seven readers and one writer, the writer rate
including checkpoint reaches 85.91 and 81.28 op/s (matched improvements
1.444× and 1.320×), versus 230.18 op/s for reference. Each complete single-mutation
P99 at 1,000 rows is lower than reference. Its full-operation P50 remains above reference,
and the attributed process writes and mixed read tails retain substantial gaps.

[Relative row slots](../adr/0077-v3-compact-row-page-slots.md) reduce the
million-row × 30-column main-file logical extent from 143.344 to 129.797
MiB and 273.281 to 259.734 MiB, versus 89.723 MiB for reference. SQL load
rates reach 356,133 and 358,620 rows/s against 310,771 rows/s; complete
delta load reaches 294,781 rows/s against 299,843. The bounded NEON
relative-coordinate control is 2.76–2.95× faster for 64–776 slots in
isolated paired measurements with exact scalar oracles.

[Retained row-backed placement](../adr/0076-v3-retained-row-placement.md)
reduces the consolidated TEXT phase at 10,000 rows from 38.008 to
11.383 ms. On the single paired 1 GiB partitioned TEXT control,
consolidation decreases from 8.013 to 0.661 s, consolidated loading
from 16.333 to 8.411 s and main extent from 2,570 to 1,288.5 MiB.
Scan including reopen and verification reaches 0.444 and 0.411 s
versus 0.422 s for reference. Peak RSS remains approximately 56.6–56.8 MiB
versus 46.5 MiB; the single pair requires repetition to resolve differences.

The [terminal grouped JOIN proof](../spec/models/v3-paged-joins.md#replay-only-changes-of-comparison-topology)
reuses exact comparison topology and debit. Grouped JOIN at 100,000 rows
reaches 25.639 and 27.417 ms from 30.363 and 31.939 ms, versus 23.761 ms
for reference. At 10,000 rows grouping and three-relation JOIN retain
larger gaps. The remaining optimization priorities include durable image
traffic, mixed read tails, nonindexed TEXT predicates, multi-relation JOINs,
initial reads and analytical residency. The protected admission remains
inconclusive on the measured host build 26C91, which differs from the
protected configuration 26B131.

### Narrow rows, TEXT execution and durable I/O, 22 December 2026

The [new paired native campaign](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/README.md)
compares the exact compact-overlap native source at local archive revision
`c10331cd26c2d4dcdd9d8b63ac368c1a7a302d6f`. All 355 observations
across 25 profiles passed their exact workload oracles and the independent
validator recalculated 3,386 statistical rows. The [complete report](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/results.md)
retains source and binary identities, workloads, matched statistics,
resource counters and observed spread.

[Deferred empty WAL synchronization](../adr/0071-v3-defer-empty-wal-sync.md)
reduces the million-row reopen to 0.349 and 0.401 ms from 6.020 and
3.892 ms, compared with 0.998 ms for the reference. The first subsequent
write settles the pending synchronization before arming and all four
armed synchronization boundaries retain their original ordering.
[Narrow BIGINT rows](../spec/models/v3-narrow-bigint-rows.md) reduce the
million-row × 30-column main-file length from 193.188 to 143.344 MiB
and from 323.125 to 273.281 MiB. Commit and checkpoint decrease to 604
and 612 ms from 651 and 674 ms. The reference measures 89.723 MiB and
123 ms. The trial to omit zero WAL transfer tails was retired after the
[rejected design evaluation](../adr/0073-v3-sparse-canonical-wal.md).

The [short TEXT primary-order observation](../spec/models/v3-paged-ordered-and-aggregate-select.md#completed-short-text-primary-order-observation)
reuses an exact completed checked owner, including row-only logically
consolidated tables. At 10,000 rows, the ordered range P50 decreases from
3.023 to 0.071 ms and 3.077 to 0.071 ms, against 0.018 ms for the reference.
The [bounded overflow read windows](../spec/models/v3-overflow-leaf.md#bounded-native-read-windows)
and [complete owning ordered TEXT result](../spec/models/v3-paged-statement-results.md#complete-owning-ordered-text-result)
reduce redundant native transfers and intermediate payload staging. The
1 GiB partitioned TEXT read including reopen and verification changes
from 1.250 to 0.451 s in delta and from 3.333 to 1.368 s in consolidated
storage. The corresponding reference is 0.450 s. The separate 32 MiB
control and the single 1 GiB observations retain their own boundaries.
The consolidated 1 GiB load is slower in that pair, and selected concurrent
latency tails and analytical residency increase. The preceding 17 GiB
population retains its historical measurement boundaries.

The comparison remains a local performance observation on host build
26C62. The protected admission requires build 26B131 and remains inconclusive.

### Contiguous reads, terminal cardinality and typed staging on SDK 27.3

The [19 December historical native campaign](../../engineering/evidence/native-v3-contiguous-read-2026-12-19/README.md)
compares the exact acknowledged predecessor and final V3 production manifests on Apple M4,
macOS build 26C62, SDK 27.3 and libc++ 220106. The 85 paired stock processes cover five
table shapes through 1,000,000 rows and 30 columns, and the 150 additional admission
processes cover eight small and intermediate shapes. All profiles use fresh durable
fixtures, the same SQL result oracle and the reference checkpoint boundary. The
[complete historical result tables](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/results.md)
retain the per-shape results, preparation controls and source attestations.

The table reports separate process medians before and after the change. C/P is the
median of the paired candidate/prior ratios followed by their observed minimum and
maximum. Values below 1 indicate a reduction. The range describes the observed
pair ratios. There are three pairs at this table shape.

| Durable SQL, 1,000,000 rows × 30 columns | V3 delta before → after | Delta C/P [min, max] | V3 consolidated before → after | Consolidated C/P [min, max] | External reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| Initial open | 32.967 → 30.128 ms | 0.914 [0.756, 1.334] | 28.264 → 37.284 ms | 1.243 [1.163, 1.319] | 15.697 ms |
| SQL load | 4.153 → 2.852 s | 0.686 [0.683, 0.687] | 4.169 → 2.905 s | 0.697 [0.685, 0.730] | 3.181 s |
| Commit and checkpoint | 1.187 → 1.162 s | 0.979 [0.978, 1.039] | 1.151 → 1.147 s | 0.996 [0.981, 0.997] | 0.123 s |
| Consolidation | — | — | 3.248 → 2.223 s | 0.673 [0.669, 0.702] | — |
| BEGIN, point UPDATE and rollback | 65.54 → 68.33 µs | 0.986 [0.801, 1.061] | 67.04 → 71.38 µs | 1.055 [0.845, 1.080] | 25.54 µs |
| Reopen | 5.009 → 5.959 ms | 1.065 [0.709, 1.850] | 4.440 → 5.053 ms | 1.138 [0.872, 1.154] | 1.088 ms |
| COUNT, first call | 50.169 → 0.115 ms | 0.002282 [0.002261, 0.002491] | 43.710 → 0.124 ms | 0.002822 [0.002745, 0.002836] | 24.501 ms |
| COUNT, repeated | 1.083 → 1.208 µs | 1.071 [1.000, 1.115] | 1.083 → 1.250 µs | 1.201 [1.154, 1.214] | 23.67 ms |
| Filtered SUM, first call | 169.944 → 153.102 ms | 0.916 [0.865, 0.941] | 114.186 → 114.841 ms | 1.007 [0.930, 1.068] | 60.092 ms |
| Filtered SUM, repeated | 1.625 → 1.708 µs | 1.051 [1.026, 1.080] | 1.667 → 1.750 µs | 1.075 [0.875, 1.109] | 60.11 ms |
| Grouped COUNT, first call | 173.767 → 156.236 ms | 0.907 [0.860, 0.956] | 120.499 → 118.311 ms | 0.944 [0.831, 0.982] | 211.769 ms |
| Grouped COUNT, repeated | 2.709 → 3.000 µs | 1.015 [1.000, 1.385] | 2.917 → 3.375 µs | 1.209 [0.864, 1.229] | 213.29 ms |
| Point lookup, first call | 94.38 → 93.54 µs | 0.955 [0.755, 1.043] | 300.83 → 306.46 µs | 0.990 [0.851, 1.019] | 84.88 µs |
| Point lookup, repeated | 2.17 → 2.25 µs | 1.020 [1.019, 2.000] | 2.08 → 2.38 µs | 1.061 [1.056, 1.300] | 21.38 µs |
| First ordered 128-row window | 2.335 → 0.195 ms | 0.085 [0.079, 0.085] | 2.754 → 0.670 ms | 0.245 [0.229, 0.259] | 0.173 ms |
| Repeated ordered window | 34.42 → 33.83 µs | 0.999 [0.928, 1.061] | 32.46 → 33.96 µs | 1.050 [0.982, 1.058] | 137.54 µs |
| First 16-key join after the covering window | 73.33 → 69.96 µs | 1.006 [0.808, 1.038] | 76.88 → 70.17 µs | 0.913 [0.791, 0.962] | 42.25 µs |
| Repeated 16-key join | 16.29 → 15.67 µs | 0.940 [0.880, 1.053] | 16.92 → 16.29 µs | 0.985 [0.936, 1.037] | 18.00 µs |
| Process peak RSS | 13.34 → 13.42 MiB | 1.011 [0.992, 1.012] | 14.27 → 14.16 MiB | 0.996 [0.992, 1.001] | 11.72 MiB |
| Main file logical size | 354.98 → 354.98 MiB | 1.000 [1.000, 1.000] | 743.92 → 743.92 MiB | 1.000 [1.000, 1.000] | 89.72 MiB |
| Allocated file space | 368.11 → 368.11 MiB | 1.000 [1.000, 1.000] | 752.11 → 752.11 MiB | 1.000 [1.000, 1.000] | 96.06 MiB |

The first COUNT on the same live owner after commit or consolidation falls to
114.50 and 123.58 µs. Its paired candidate/prior ratios are 0.002282 and
0.002822, equivalent to approximately 438× and 354× speedups for this
operation. The reference/candidate paired latency ratios are 213.91 and
198.26. The canonical construction witness certifies the exact registered epoch,
descriptor, applicable directory and visit bounds and live cardinality. The terminal
query can settle its original logical work without a directory walk. A reopened owner
first establishes its ordinary checked count. The repeated-query timings reuse the
exact same checked owner and admitted inputs.

SQL loading improves by 31.4% and 30.3% in paired median, with improvements
in every pair. The resulting 2.852 and 2.905 seconds also improve on the
3.181-second reference median. Consolidation decreases from 3.248 to 2.223 seconds
(32.7% paired reduction). The typed private append and complete key-frame checks retain
the ordered validation and rollback obligations. The commit and checkpoint stage
remains around 1.15 seconds for both layouts, versus 122.88 ms for the reference
(paired reference/candidate ratios 0.106 and 0.107). The stage measures the entire
durable commit and reference checkpoint boundaries separately from loading.

The first ordered window improves by 91.5% and 75.5% in paired median, to 194.58 and
670.50 µs. The reference median is 173.42 µs, with paired reference/candidate
ratios 0.891 and 0.250. The corresponding 1,000×3 first-window ratios are 0.481 and
0.588, and the 10,000×3 ratios are 0.073 and 0.082. These results cover the
cost-admitted consecutive-key cursor with the checked source and locator bounds.
The 1,000×3 and 10,000×3 first JOIN ratios are 0.425/0.204 and 0.223/0.207
for delta/consolidated respectively. The million-row stock first JOIN retains its
preceding covering window and remains slower than the reference. Repeated windows,
point lookups and JOINs retain their distinct same-owner boundaries.

The 80 independent admission-boundary observations validate the exact
quarter-source interval in both layouts and widths. The paired median of the
first live window ranges from 0.915 to 1.048 at 256 rows with 64 selected keys,
and from 0.778 to 0.916 at 512 rows with 128 selected keys. The live-window
control at 100,000×30 measures 1.925 → 0.322 ms in delta and 2.265 → 0.611 ms
in the consolidated layout. After reopen, the first range scan measures
16.658 → 15.164 ms and 27.200 → 26.581 ms. A second disjoint interval reuses its
checked observed extent. Its latency falls from 16.564 to 0.190 ms and from
26.950 to 0.622 ms. The first COUNT as the first SQL read of a reopened owner
measures 4.577 → 4.055 ms and 4.585 → 4.085 ms.

The 40 isolated JOIN observations on reopened owners record first independent
JOIN latencies of 17.446 → 15.648 ms and 25.122 → 22.752 ms. With a preceding
covering window the candidate medians are 110.25 and 120.83 µs. The 26 private
planner observations confirm the exact durable byte oracle, including
22,713 planned pages at 1,000,000×30. Combined planning and publication have
paired median ratio 1.050 [0.969, 1.083]. The 80 isolated repeated-query
processes retain the 31-call steady-state distributions. COUNT paired median
ratios range from 0.851 to 1.048, and point lookup from 0.957 to 1.044.
The percentile 90 distribution remains variable on some profiles. All seven
controls comprise 481 exact observations of the admitted source pair.

The first grouped COUNT improves in every million-row pair and is faster than
the reference in both layouts (paired reference/candidate ratios 1.355 and 1.790).
The first filtered SUM still costs 153.10 and 114.84 ms compared with 60.09 ms
for the reference. Repeated same-input COUNT, grouped COUNT and SUM results have
microsecond-scale latency under their bounded checked caches. The current report
retains the higher paired median for consolidated repeated COUNT at this shape
(1.201, range 1.154–1.214) and for delta repeated SUM (1.051, range 1.026–1.080).

The initial consolidated open is slower in every million-row pair (ratio 1.243,
range 1.163–1.319), and the reopen and rollback measurements retain overlapping
paired intervals with some slower processes. At 10,000×30 consolidated repeated
COUNT has ratio 1.500 (1.305–2.193). At 100,000×30 consolidated repeated grouped
COUNT and point lookup have ratios 1.290 (1.183–1.426) and 2.039 (1.273–2.160).
The report preserves the measured short-call distribution and residual variance.

The million-row peak RSS is 13.42 and 14.16 MiB, close to the previous source
and above the 11.72 MiB reference median. Logical file lengths are exactly
372,228,096 and 780,058,624 bytes in both V3 arms, versus 94,081,024 bytes
for the reference. Allocated file bytes are also unchanged from the prior V3
source. Durable write latency, file size, reopen and first filtered SUM remain
the principal measured gaps.

The fixed native protected-performance admission remains inconclusive because the
measured macOS build 26C62 differs from the accepted build 26B131. The recorded
paired Release observations apply to the stated host and workload boundaries.

### Prior dense constructions and checkpoint reuse on SDK 27.3

The [historical native campaign](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/README.md)
compares the two exact local V3 sources on Apple M4. The 85 paired stock
observations cover both layouts and the reference at five table shapes
through 1,000,000 rows and 30 columns; the independent live/reopened
window, JOIN, checkpoint, planner and staged controls add 166
observations. The exact results and the manifest of each source were
verified across all six controls.

| Durable SQL, 1,000,000 rows × 30 columns | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| COUNT, first call | 53.81 → 48.64 ms | 50.28 → 44.75 ms | 24.66 ms |
| COUNT, repeated | 1.50 → 1.04 µs | 1.17 → 1.08 µs | 24.20 ms |
| Filtered SUM, first call | 170.45 → 176.45 ms | 133.74 → 117.55 ms | 61.01 ms |
| Filtered SUM, repeated | 1.54 → 1.58 µs | 1.58 → 1.62 µs | 58.88 ms |
| Grouped COUNT, first call | 167.16 → 181.05 ms | 129.68 → 126.80 ms | 223.93 ms |
| Grouped COUNT, repeated | 2.88 → 2.75 µs | 2.92 → 2.79 µs | 213.87 ms |
| Point lookup, first call | 102.83 → 95.17 µs | 323.38 → 299.79 µs | 93.71 µs |
| First ordered 128-row window | 161.86 → 2.34 ms | 271.59 → 2.79 ms | 0.178 ms |
| Repeated ordered window | 33.96 → 32.08 µs | 39.29 → 32.63 µs | 138.33 µs |
| First 16-key join after the covering window | 89.58 → 76.38 µs | 94.88 → 77.71 µs | 39.42 µs |
| Repeated 16-key join | 16.63 → 15.00 µs | 17.38 → 16.42 µs | 17.79 µs |
| BEGIN, point UPDATE and rollback | 75.00 → 72.08 µs | 81.96 → 73.29 µs | 26.50 µs |
| Commit and checkpoint | 1.204 → 1.133 s | 1.171 → 1.147 s | 116.72 ms |
| Process peak RSS | 16.73 → 13.25 MiB | 19.52 → 14.16 MiB | 11.73 MiB |

The first-window strategy uses a canonical dense construction bound to
its acknowledged native epoch, with at most 128 matched keys and at
least 256 source rows per selected key for a nonempty interval. It
settles the original checked row, visit, byte, projection and work
admission. The independent 100,000×30 control measures the live-owner
window at 1.90 and 2.30 ms compared with 16.39 and 26.42 ms before.
On a reopened file the corresponding whole checked traversal is
16.84 and 27.61 ms, compared with 15.95 and 26.29 ms. Construction
witnesses do not survive reopening. The exact source and fixture-bound
test results describe this admitted contract and physical I/O caveats.

The 100,000×30 checkpoint control without a supplied extent needs
approximately 1.66 seconds for its first rollback, including a complete
checked census. Subsequent rollbacks on the exact epoch take 8.38 and
8.13 µs, compared with 1.684 and 1.700 seconds. With an already checked
supplied extent, repeated rollbacks improve from 35.54 and 31.50 µs
to 5.79 and 5.96 µs. Every file image survives these transactions unchanged.

The independent large staged 4,097-frame commit reduces its paired
median by 8.2% and 10.6% for sparse and dense carriers; the additional
bounded transfer buffer raises its isolated peak RSS by roughly 0.44 MiB.
The one-million-row private planner reduces the paired publication
latency by 9.3% and process peak RSS by 23.5%, while its planning time
varies by +3.7% in paired median. All main images and retired WALs agree.

The initial 1,000-row JOIN regression led to the measured selectivity
guard. The final comparison still includes a +16.9% paired median for
the small delta first JOIN and +27.1% for the small delta first window.
At 10,000×3 the first JOIN improves by 68.1% and 86.5% in paired median.
The complete report retains the timing variation of the ordinary
fallback and reopen profiles, the smaller-source residency results,
and the two isolated lock contention diagnostics whose complete
reruns passed. The pinned host admission remains inconclusive.

### Prior checked private streams and grouped results on SDK 27.3

The [historical native campaign](../../engineering/evidence/native-v3-checked-streams-2026-12-19/README.md)
compares the two exact local V3 sources on Apple M4, SDK 27.3 and Apple
Clang build 21000503. The 55 stock processes cover both layouts at three
sizes through 1,000,000 rows and 30 columns. The independent JOIN and
private planner controls include 40 and 26 additional processes. All
observations match the exact result oracles.

| Durable SQL, 1,000,000 rows × 30 columns | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| COUNT, first call | 65.19 → 53.91 ms | 63.79 → 50.68 ms | 24.47 ms |
| COUNT, repeated | 1.00 → 1.92 µs | 1.13 → 1.00 µs | 23.53 ms |
| Filtered SUM, first call | 183.38 → 176.35 ms | 134.45 → 130.40 ms | 59.84 ms |
| Filtered SUM, repeated | 1.58 → 1.58 µs | 1.54 → 1.62 µs | 59.06 ms |
| Grouped COUNT, first call | 193.87 → 173.79 ms | 150.71 → 124.54 ms | 216.25 ms |
| Grouped COUNT, repeated | 191.66 ms → 3.33 µs | 148.27 ms → 3.25 µs | 211.31 ms |
| Point lookup, first call | 110.38 → 97.71 µs | 427.83 → 292.38 µs | 91.13 µs |
| Point lookup, repeated | 2.38 → 2.67 µs | 2.33 → 2.29 µs | 21.21 µs |
| First ordered 128-row window | 169.66 → 166.02 ms | 268.21 → 269.52 ms | 0.178 ms |
| First 16-key join after the covering window | 140.29 → 82.13 µs | 132.71 → 92.04 µs | 40.83 µs |
| Repeated 16-key join | 43.25 → 16.13 µs | 44.33 → 16.75 µs | 17.00 µs |
| BEGIN, point UPDATE and rollback | 55.04 → 74.21 µs | 52.58 → 84.50 µs | 25.13 µs |
| Commit and checkpoint | 1.84 → 1.17 s | 1.82 → 1.19 s | 114.71 ms |
| Process peak RSS | 16.58 → 16.72 MiB | 19.42 → 19.48 MiB | 11.78 MiB |

The isolated dense private planner at a million rows reduces preparation
from 1.278 to 0.679 s (-47.0% paired median) and total commit from 1.764
to 1.183 s (-33.0%). Every main image and retired WAL has the same digest
within its workload; page count and file extent are unchanged. The stock
commit improves by 36.3% and 35.5% in paired median. The completed
grouping hit applies only to admitted single-lane, nonnullable BIGINT
groups with at most 16 keys and an exact registered owner. The first
call still performs the complete checked traversal. The selected-column
point reader validates each reached encoded tile before accessing its
requested lane.

The isolated JOIN alone on 100,000 rows takes 16.01 ms in delta and
25.04 ms in consolidated, compared with 17.16 and 33.62 ms previously.
The rollback control compares an identical prepared point and window
before and after a JOIN, in 40 further processes. Without the JOIN, the
first rollback has paired ratios of 0.986 and 1.017. After the JOIN the
ratios are 1.265 and 1.291. The prior JOIN's preparation benefited the
following rollback more strongly. The 680 rollback operations retain the
same exact main and WAL images. The stock COUNT timing samples retain
the observed variation, including individual microsecond outliers in
the repeated delta profile. The report retains every paired observation.

The first ordered window continues to require the complete checked
source traversal. Storage extent, cold SUM, durable commit and peak
memory remain material differences relative to the reference. The
protected performance contract's host admission remains inconclusive
on macOS 26C62; the paired local native results apply to the measured
host and workloads.

### Prior first-read comparison on SDK 27.3

The [first-read and point-reuse campaign](../../engineering/evidence/native-v3-first-read-staging-2026-12-19/README.md)
compares the prior accepted V3 source with the next candidate on the same
Apple M4, SDK 27.3 and Apple Clang build 21000503. Both arms admit the
reviewed native comparison strategies, and paired Release processes cover
both layouts through 1,000,000 rows and 30 columns.

| Durable SQL, 1,000,000 rows × 30 columns | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Filtered SUM, first call | 362.61 → 178.84 ms | 269.13 → 142.28 ms | 60.08 ms |
| Filtered SUM, repeated | 1.71 → 1.63 µs | 1.67 → 1.71 µs | 58.99 ms |
| Point lookup, repeated | 49.33 → 2.21 µs | 242.38 → 2.21 µs | 22.58 µs |
| Grouped COUNT, repeated | 205.77 → 206.29 ms | 151.24 → 154.86 ms | 210.11 ms |
| First ordered 128-row window | 175.55 → 178.81 ms | 374.15 → 279.29 ms | 0.169 ms |
| BEGIN, point UPDATE and rollback | 121.67 → 55.33 µs | 374.46 → 56.42 µs | 24.71 µs |
| Commit and checkpoint | 1.80 → 1.80 s | 1.80 → 1.81 s | 116.85 ms |
| Process peak RSS | 16.48 → 16.55 MiB | 19.28 → 19.39 MiB | 11.78 MiB |

A direct nonnullable BIGINT SUM on the filtered column can prove the
ordered fold during the checked first pass. Speculative overflow or
insufficient replay allowance takes the ordinary second traversal.
The native point binding retains one checked fixed-width hit for
subsequent requests on its exact registered epoch, including eligible
sparse UPDATEs. Consolidated narrow ordered windows borrow validated
blocks and decode only the reached key and selected cells.

The independent 100,000-row join control measures an initial row-only
join at 42.85 → 17.58 ms by retaining the complete selected narrow
interval for the second operand. Consolidated initial join times are
34.41 → 34.40 ms. The two paths continue to check their admitted
source lanes and settle the ordinary work and result ownership.

In the million-row control, consolidated reopen varies from 3.06 to
5.21 ms, and the first consolidated point read from 435.25 to
470.67 µs. The full report records each phase and the individual paired
ratios. The stage allocation experiment was rejected after 56 checked
observations because append latency increased with a marginal APFS
allocation gain on large queues. The accepted candidate retains
the ordinary private staging transport and durable publication contract.

### Previous native comparison on SDK 27.3

The [paired range, aggregate and WAL campaign](../../engineering/evidence/native-v3-range-sum-reuse-2026-12-18/README.md)
compares the previous revision and the candidate on Apple M4 with Apple
Clang build 21000503. The previous revision declines the native comparison
strategies on this compiler. After checking 903 reachable libc++ headers,
nine preprocessed comparison bodies and the native comparison traces, the
candidate admits the exact compiler and SDK combination. Both layouts are
measured in paired Release processes at 1,000, 100,000 and 1,000,000 rows.

| Durable SQL, 1,000,000 rows × 30 columns | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| COUNT, repeated | 1.08 → 1.13 µs | 1.04 → 1.58 µs | 23.77 ms |
| Grouped COUNT, repeated | 12.59 s → 207.15 ms | 12.68 s → 155.63 ms | 211.76 ms |
| Filtered SUM, first call | 363.80 → 366.02 ms | 272.55 → 269.56 ms | 59.28 ms |
| Filtered SUM, repeated | 364.38 ms → 2.25 µs | 273.02 ms → 1.88 µs | 60.13 ms |
| First ordered 128-row window | 179.16 → 177.85 ms | 384.74 → 380.15 ms | 0.172 ms |
| Same ordered window, repeated | 35.46 → 36.75 µs | 36.71 → 34.33 µs | 137.50 µs |
| First 16-key join after the covering window | 450.31 ms → 148.17 µs | 345.21 ms → 139.21 µs | 39.12 µs |
| Commit and checkpoint | 1.84 → 1.84 s | 1.83 → 1.81 s | 116.78 ms |
| Process peak RSS | 24.59 → 16.48 MiB | 22.23 → 19.38 MiB | 11.75 MiB |

The repeated direct filtered BIGINT SUM borrows a completed witness from the
same registered immutable epoch and charges the original logical work. The
first SUM establishes that witness with the ordinary checked passes. An
ascending, complete, narrow ordered window can also cover subsequent derived
join operands. Isolated 100,000-row controls measure a first join after
opening at 46.16 ms in delta and 34.87 ms after consolidation. With the
covering window already established, the first join measures 161.83 and
162.33 µs, respectively. Window preparation is measured separately.

For 4,097 staged WAL frames the commit median changes from 115.25 to
109.22 ms, with a paired median ratio of 0.956 and the same measured peak
RSS. The frame CRC provides the checked embedded page CRC. The first
ordered window, first filtered SUM, initial join without a covering window,
durable commit and file size remain significant gaps.

The historical protected performance contract still requires macOS build
26B131. Local paired measurements use build 26C62. The report retains the
inconclusive protected admission, exact oracles, observations and verification
logs for the current host.

### Previous SDK 27.3 comparison

The [paired gap-reduction campaign](../../engineering/evidence/native-v3-gap-reduction-2026-12-15/README.md)
uses Apple M4 with the same native Release settings for both GlifiStore
revisions. SDK 27.3 now admits the paged comparison strategies after
checking the libc++ implementation and execution traces. The candidate
also reuses checked projected rows, sparse UPDATE bindings and WAL frame
checksums.

| Durable SQL, 100,000 rows × 30 columns | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Grouped COUNT, repeated | 1,311.92 → 17.40 ms | 1,378.47 → 13.48 ms | 20.24 ms |
| Filtered SUM, repeated | 37.32 → 31.72 ms | 29.00 → 24.00 ms | 5.59 ms |
| First ordered 128-row window | 15.88 → 15.23 ms | 41.81 → 35.24 ms | 0.162 ms |
| Point UPDATE and rollback | 134.42 → 110.04 µs | 354.29 → 338.25 µs | 18.88 µs |
| Commit and checkpoint | 177.65 → 194.18 ms | 190.00 → 173.80 ms | 34.11 ms |
| Process peak RSS | 17.22 → 16.34 MiB | 20.02 → 19.31 MiB | 11.58 MiB |

At 1,000,000 rows and 30 columns, repeated grouped COUNT takes 187.32 ms
in delta and 148.10 ms after consolidation, versus 220.19 ms in the
reference. Process peak RSS is 16.50, 19.50 and 12.05 MiB, respectively.
The first ordered window, first self-join, filtered SUM and durable commit
still favor the reference. The large fixture compares the candidate layouts
with the reference. Before-and-after pairs cover up to 100,000 rows.
[All phases and isolated WAL results](../../engineering/evidence/native-v3-gap-reduction-2026-12-15/README.md)

### One durable table at 1,000,000 rows and 30 columns

These are medians from the first integration of the December 13 V3
optimization campaign on Apple M4 with macOS 27.2.1 (26B131) and APFS.
Each layout and reference profile uses three processes. Repeated reads
summarize five calls per process. The first call follows fixture preparation,
which can warm the operating system's file cache. The reference commit interval
combines commit and checkpoint in each sample. Peak RSS covers the whole process.
[Measurement record and full scale matrix](../../engineering/evidence/native-v3-paged-efficiency-2026-12-13/README.md)

| Phase or result | V3 delta | V3 consolidated | External reference |
| --- | ---: | ---: | ---: |
| Ordered 128-row window, first call | 181.14 ms | 409.52 ms | 0.172 ms |
| Ordered 128-row window, repeated | 0.061 ms | 0.062 ms | 0.136 ms |
| Filtered SUM, repeated | 455.24 ms | 306.32 ms | 61.14 ms |
| Grouped COUNT, repeated | 245.17 ms | 176.95 ms | 224.95 ms |
| BEGIN, point UPDATE and rollback | 0.184 ms | 0.446 ms | 0.021 ms |
| Commit through WAL retirement | 2,007.78 ms | 1,841.87 ms | 138.78 ms |
| Process peak RSS | 16.34 MiB | 19.36 MiB | 11.73 MiB |

Consolidation improved the two repeated aggregates in this fixture. The
reference led on the first window, filtered SUM, point UPDATE and rollback,
and commit. V3's repeated window reused a verified window for the same
file, epoch, table and SQL input. The [earlier direct comparison](../../engineering/evidence/native-v3-paged-reference-2026-12-13/README.md)
records setup, reopen, file allocation and additional SQL cases, including
the next-row rejection in both V3 layouts. Its figures describe its own revision.

### Later paired native changes

The December 15 campaigns compare successive GlifiStore revisions on the same
Apple M4, macOS 27.3 (26C62) and APFS host. The values below are medians for
each arm. The original reports give medians of paired ratios and raw
observations separately.
[Binding reuse](../../engineering/evidence/native-v3-binding-reuse-2026-12-15/README.md) ·
[WAL apply](../../engineering/evidence/native-v3-wal-apply-2026-12-15/README.md)

| Workload and boundary | Size | Before | Candidate |
| --- | ---: | ---: | ---: |
| Present TEXT lookup, repeated | 100,000 × 2 | 52.92 µs | 35.29 µs |
| Absent TEXT lookup in a verified interval, repeated | 100,000 × 2 | 30.79 µs | 12.71 µs |
| Unfiltered COUNT(*), repeated | 100,000 × 2 | 19.00 µs | 0.583 µs |
| Initial durable delta commit | 100,000 × 30 | 198.87 ms | 188.80 ms |
| Opt-in paged consolidation | 100,000 × 30 | 147.07 ms | 137.69 ms |
| Prepared contiguous WAL images, commit through retirement | 4,097 frames | 117.15 ms | 98.47 ms |
| First isolated open of identical consolidated files with empty WAL | 100,000 × 30 | 3.97 ms | 4.49 ms |

Checked bindings reduce repeated-read overhead. The first COUNT(*) controls
still pay for directory traversal and validation. The large staged
WAL case reduced transfer calls with the same 3.81 MiB process peak RSS in
both arms. The small durable delta commit increased from 15.02 to 16.90 ms.
First isolated reopen varied widely, with a paired median ratio of 1.027.
The host build change prevented admission to the pinned historical profile.
[Protected native invariants](../spec/models/native-performance-invariants.md)

Earlier steps isolate [absent TEXT interval reuse and narrow BIGINT reads](../../engineering/evidence/native-v3-paged-read-reuse-2026-12-13/README.md)
and [inline TEXT decoding with overflow fallback](../../engineering/evidence/native-v3-inline-text-2026-12-15/README.md).
Those reports link to the original observations at immutable Git revisions.
The [retention registry](../../engineering/benchmark-retention.json) identifies
the two campaigns with raw accepted results in the current checkout.

The [historical V3 results](../../engineering/evidence/native-v3-cross-paths-local-2026-12-12/README.md)
cover one durable table of up to 1,000,000 rows and 30 columns, with and without
consolidation. Both layouts verify the derived self-join at that size.
Additional controls measure one-worker consolidation, signed-key joins and
filtered aggregate variability. The [preceding V3 campaign](../../engineering/evidence/native-v3-algorithm-review-local-2026-12-12/README.md)
measures durable single-row append to an existing ordered BIGINT table and
checks the previous snapshot and reopened result.

The [cold SQL read campaign](../../engineering/evidence/native-v3-paged-reads-local-2026-12-12/README.md)
pairs two GlifiStore revisions on the same V3 checkpoints. It separates
public open, first query and process peak RSS for demand-paged reads
and a resident ordered query.

The stock comparator uses one GlifiStore participant. The scale comparator
uses the default `max_workers = 0`, which selects a cap of one to eight
participants according to the host's hardware concurrency. The cap includes
the caller. The campaign runs one timed process at a time.

## Workload and measurements

Each sample creates a fresh table with two non-null BIGINT columns, `id` and
`value`, without an index or primary key. IDs are `1..rows`; values are
`id % 997 - 498`. Closed-form integer count and sum oracles are independent of
both engines. Data and SQL batches are prepared once outside measured intervals.
The same bound values and INSERT text are used for both backends. Batches contain
at most 128 rows. Each batch is parsed anew: the reference engine prepares, binds,
executes and finalizes each statement rather than retaining prepared statements
across batches.
This deliberately measures the shared end-to-end API path; a separately modeled
reference workload with prepared-statement reuse could perform differently.

- `bulk_insert` measures transaction begin, all batch calls and successful commit.
  In file mode, the reference engine additionally completes a checked `TRUNCATE`
  checkpoint inside this interval. GlifiStore uses its normal commit/checkpoint/WAL-retirement path.
- `aggregate` measures parsing, executing and materializing
  `SELECT COUNT(*) AS n, SUM(value) AS total, SUM(id) AS ids FROM samples`.
  Exact type/value validation is outside the timer.

Schema setup, dataset construction, configuration collection, correctness checks,
file reopen checks and cleanup are outside measured intervals. Backend order
alternates between samples. There is no background work under the program's
ownership; GlifiStore uses one participant. The opt-in materialization and
catalog-wide consolidation options remain disabled in the stock comparison.
The aggregate result is checked before a backend/sample is accepted. File mode
also closes, reopens and rechecks committed values before reporting success.

Rows are bounded to `1..100000`, default `1000`. Samples are odd `1..9`, default
`3`. These are experiment admission controls, not an increase in engine capacity.
The two-column dataset remains below existing row, global-cell, serialized-byte,
SQL-node and parameter bounds. Invalid, repeated or overflowing arguments fail
before any database or directory is created.

## File mode

File measurements require an existing explicit scratch parent.

The tool exclusively creates and owns one child directory, closes all handles
before deleting generated files, and removes that child after success. Existing
parent contents are preserved. Error paths attempt the same limited cleanup;
explicit cleanup errors produce nonzero exit status. Do not use application
databases as benchmark inputs.

The reference engine requests WAL, `synchronous=FULL`, `fullfsync=ON`,
`checkpoint_fullfsync=ON` and disabled automatic WAL checkpoints. The tool reads
back every setting and rejects an unavailable/mismatched configuration. It uses
a `TRUNCATE` checkpoint to retire the reference WAL before insertion timing ends.
These settings follow the reference library's PRAGMA contract. Setting readback
does not qualify a filesystem/device or prove physical durability equivalent to
GlifiStore's protocol. File and memory results are separate populations.

## Point UPDATE

Use `--workload point-update` to select the integer primary-key fixture.
Each backend seeds the same rows outside timing, then updates key `1` from
`-497` to `-496`. Verification checks every returned key and value, after
closing and reopening in file mode.

`point_prepare_ns` covers transaction begin and bound UPDATE execution.
`point_commit_ns` covers the respective native COMMIT. GlifiStore completes
publication and WAL retirement within COMMIT. The reference engine then runs its
separately timed `TRUNCATE` checkpoint, recorded in `point_checkpoint_ns`.
`point_commit_and_checkpoint_ns` adds the two measured reference intervals or
gives the inclusive GlifiStore COMMIT duration. The file-mode commit-only
summary reports both medians and sets its comparison ratio to null. Compare
the inclusive intervals for commit through WAL retirement.

`wal_bytes_after_commit` records the live file extent after COMMIT and before
the separate reference checkpoint. The checkpoint and WAL size are null where
inapplicable. File extents measure storage state at observation boundaries.
Individual sync latency and the amount written require separate instrumentation.

## JSONL and retained evidence

Output is JSON Lines, format version 1: a configuration record, two verified raw
backend sample records per pair and separate workload summaries. Raw durations
are integer nanoseconds from a monotonic clock. Summaries report min/median/max
and a ratio of reference median duration to GlifiStore median duration; a value
above one means GlifiStore was faster in that population. A zero clock interval
produces a null ratio.
No automatic success threshold or 5x claim follows from printing a ratio.

Configuration records include effective reference runtime limits, compile options,
PRAGMAs and versions; GlifiStore limits/options; compiler/CMake/system/processor;
configuration flags; instrumentation; and configure-time Git revision/dirty state.
This is not a complete source identity: retain exact source hashes and
`compile_commands.json`, plus OS/SDK, CPU, filesystem, storage device, command line
and competing-workload observations with any performance evidence. Reconfigure
after source/flag changes so configure-time metadata is current.

The executable does not report backend RSS: same-process peak RSS accumulates
across backend order and cannot establish each backend's independent peak. Small
sample counts support descriptive observations, not confidence intervals, p95,
steady-state throughput, all workloads, arbitrary database sizes or release gates.
Its capacity targets remain planned until their separate acceptance evidence exists.

Use the [retention registry](../../engineering/benchmark-retention.json)
to find the accepted current campaigns and their source manifests. Earlier
comparisons remain inspectable in the
[benchmark documentation archive](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/development/reference-comparison.md).

## Protected native measurements

The [performance invariants](../spec/models/native-performance-invariants.md)
pin the accepted source, fixture digests and limits for the protected native
cases. Configure native Release builds with SQL reference comparison enabled
for both clean source checkouts. Pass those build directories and the exact
candidate revision to the qualification runner. It refreshes both builds,
links the probes afresh and writes the observations and their provenance to a
new evidence directory.

```sh
python3 engineering/qualify_native_performance.py \
  --prior-build "$PRIOR_RELEASE" --candidate-build "$CANDIDATE_RELEASE" \
  --candidate-revision "$CANDIDATE_REVISION" --output "$NEW_EVIDENCE_DIRECTORY"
```

Exit 0 records a pass for all protected measurements. Exit 1 records a
measured regression. Exit 2 reports an inconclusive run. Preserve a matching
raw trace and its provenance when accepting a candidate. The contract also
records a separate 21-pair control for the composite in-memory DELETE.
The original
[algebra campaign](../../engineering/evidence/native-execution-algebra-local-2026-12-06/README.md)
retains its own reproduction procedure.
