# Performance {#performance}

@tableofcontents

Use the @subpage performance_results "Complete performance results" to review the
latest retained measurements, the latency distributions by profile and the
links to raw observations, telemetry and reproduction commands. This page
records the 20 December 2026 comprehensive baseline and the subsequent
paired analytical and system optimizations on the same host.
For a systematic treatment of experimental design, mathematical performance
models and the interpretation of retained measurements in English, see
@ref book_verification. The complete campaign report reproduces the retained
source tables and their original terminology.

## Verified catalog reuse and cross-gap misses, 26 December 2026 {#performance_checked_owner_ranges}

[Native controls](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/README.md) · [All intervals](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/results.md) · [Mixed profiles](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/mixed-results.md) · [Independent pair cases](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/pair-results.md).

At one million rows the first reopened miss takes 46.259 → 44.975 ms.
After this proof, the next three negative lookups across distinct leading
keys take 45,069.084 → 17.167 µs, a 2,625× quotient of arm medians.
The reference takes 5.666 µs on its first miss and
10.083 µs on subsequent probes. The authority scan remains
the main unresolved latency cost. The earlier campaign reused one tuple.
Its timings cannot serve as the control for this cross-gap treatment.

Delta completed writes/s including checkpoint have a paired change of
+4.2% with two clients and +0.5% with eight on 10,000 rows.
Eight-client delta read P99 has a paired change of +11.4%.
Both layouts have a single durable writer. Catalog reuse removes redundant
preparation I/O while most wall time remains exposed to synchronization.
The population has just three matched repetitions per scale and layout.
The interval includes the workload's final checkpoint. Ratios divide within
pairs before taking the median. Absolute columns are independent medians.
The last column reports the observed paired range. Inspect all four profiles
and denominators when comparing process peaks, write completion and tails.

### Cross-gap probes

The leading BIGINT varies across four populated prefixes. The trailing
BIGINT lies strictly below the observed minimum. Each complete checked
negative traversal now records the second coordinate extrema while settling
the existing locator and byte charges. This extra proof uses constant
storage. Its owner is the retained generation with identical checked limits.
A new owner on reopen still needs independent validation for an unproved
negative. All arms exercise live results, mutations and final recovery.

| Boundary | Prior | Candidate | SQL reference | Candidate/prior [min, max] |
| --- | ---: | ---: | ---: | ---: |
| 1,000 rows, first miss (ms) | 0.0750 | 0.0768 | 0.0053 | 0.8838 [0.8198, 1.023] |
| 1,000 rows, later miss, other gaps (µs) | 56.6670 | 1.7910 | 5.2090 | 0.02959 [0.02265, 0.0375] |
| 10,000 rows, first miss (ms) | 0.4550 | 0.4435 | 0.0054 | 0.9831 [0.9745, 0.984] |
| 10,000 rows, later miss, other gaps (µs) | 400.0830 | 9.6670 | 7.3750 | 0.02414 [0.02385, 0.0242] |
| 100,000 rows, first miss (ms) | 4.3015 | 4.1994 | 0.0078 | 0.9763 [0.9604, 0.9783] |
| 100,000 rows, later miss, other gaps (µs) | 3,969.2920 | 9.2920 | 7.3330 | 0.002365 [0.002307, 0.002614] |
| 1,000,000 rows, first miss (ms) | 46.2590 | 44.9753 | 0.0057 | 0.9723 [0.9347, 0.9836] |
| 1,000,000 rows, later miss, other gaps (µs) | 45,069.0840 | 17.1670 | 10.0830 | 0.0003809 [0.0003183, 0.000426] |
| 1,000,000 rows, live hit (µs) | 20.7705 | 20.4380 | 7.5835 | 0.99 [0.9671, 1.035] |
| 1,000,000 rows, UPDATE preparation (ms) | 76.5888 | 70.3631 | 0.0233 | 0.9187 [0.8535, 1.068] |
| 1,000,000 rows, UPDATE acknowledgment (ms) | 17.4300 | 15.6807 | 11.9319 | 0.8446 [0.8275, 1.029] |
| 1,000,000 rows, peak RSS (MiB) | 14.4375 | 14.4219 | 9.4844 | 0.9989 [0.9935, 1.008] |

### Mixed durability controls

One writer shares a generation with the remaining readers. Matched processes
use the same input and full durability oracle. Private replacement on the
exact owner may now borrow its previously checked catalog synchronously.
A rebase still rereads current membership. These trials also include the
earlier publication and reader gates. The database retains its ordinary
redo and durability path.

| Boundary | Prior | Candidate | SQL reference | Candidate/prior [min, max] |
| --- | ---: | ---: | ---: | ---: |
| 1,000, 2 clients, consolidated writes/s | 168.8046 | 176.2611 | 262.2982 | 1.044 [0.9678, 1.098] |
| 1,000, 2 clients, delta writes/s | 168.7983 | 170.1237 | 262.2982 | 1.016 [0.9377, 1.077] |
| 10,000, 2 clients, consolidated writes/s | 169.7563 | 169.6896 | 248.3890 | 0.9996 [0.9047, 1.027] |
| 10,000, 2 clients, delta writes/s | 171.4296 | 183.5067 | 248.3890 | 1.042 [0.9964, 1.128] |
| 10,000, 4 clients, consolidated writes/s | 165.2903 | 169.7324 | 252.8925 | 1.027 [1.01, 1.043] |
| 10,000, 4 clients, delta writes/s | 177.0929 | 166.4482 | 252.8925 | 0.949 [0.8989, 0.9615] |
| 10,000, 8 clients, consolidated writes/s | 177.2896 | 178.4484 | 264.6993 | 0.9867 [0.9677, 1.007] |
| 10,000, 8 clients, consolidated read P99 (µs) | 265.9580 | 263.1250 | 172.6670 | 1.058 [0.9757, 1.166] |
| 10,000, 8 clients, consolidated read P50 (µs) | 30.4790 | 30.0625 | 11.1880 | 0.9691 [0.8954, 1.072] |
| 10,000, 8 clients, consolidated write P95 (ms) | 15.0977 | 16.0265 | 4.0232 | 0.9938 [0.9467, 1.079] |
| 10,000, 8 clients, consolidated peak RSS (MiB) | 11.8906 | 11.9844 | 7.7656 | 0.9987 [0.9961, 1.014] |
| 10,000, 8 clients, delta writes/s | 171.4502 | 172.3409 | 264.6993 | 1.005 [0.98, 1.108] |
| 10,000, 8 clients, delta read P99 (µs) | 219.3750 | 245.6250 | 172.6670 | 1.114 [1.06, 1.158] |
| 10,000, 8 clients, delta read P50 (µs) | 22.2710 | 25.2295 | 11.1880 | 1.133 [1.11, 1.134] |
| 10,000, 8 clients, delta write P95 (ms) | 16.1089 | 15.9081 | 4.0232 | 0.9846 [0.9424, 1.001] |
| 10,000, 8 clients, delta peak RSS (MiB) | 10.9062 | 10.9062 | 7.7656 | 1.001 [0.9914, 1.013] |

The interval for automatic sparse release is zero in both measured data sets.
Scheduled physical maintenance now tracks up to one page of synchronized
ranges for the live owner. Both roots still undergo a census. The native
fault observer checks range submissions and final barriers independently.
Host admission remains inconclusive for the protected performance gate.

## Concurrent private preparation and first composite misses, 26 December 2026 {#performance_generation_checkpoint}

[Native observations](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-generation-checkpoint-2026-12-26/README.md) · [All measured boundaries](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-generation-checkpoint-2026-12-26/results.md) · [Mixed workload](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-generation-checkpoint-2026-12-26/paired-summary.csv) · [Composite point tests](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-generation-checkpoint-2026-12-26/pair-summary.csv).

The 60 mixed trials use one writer and the remaining clients as readers.
A writer keeps the mutation mutex during eligible private point preparation.
The existing publication gate and durable barriers still apply. The 36 reopen
trials measure one million rows at the largest size. The first negative probe
runs after successful hits, so the OS and database can already have hot pages.
The writes/s interval includes the final checkpoint. The first three numeric
columns show arm medians across three trials. The ratio column gives the median
of three matched candidate/prior values. The last column gives their range.

| Scenario | Prior | Candidate | SQL reference | Paired candidate/prior | Observed paired range |
| --- | ---: | ---: | ---: | ---: | ---: |
| 10,000 rows, 2 clients, consolidated writes/s | 192.1825 | 187.5764 | 253.8131 | 0.971 | 0.958–1.011 |
| 10,000 rows, 2 clients, delta writes/s | 204.8712 | 179.4239 | 253.8131 | 0.883 | 0.876–0.929 |
| 10,000 rows, 4 clients, consolidated writes/s | 197.0642 | 194.4058 | 248.8047 | 1.018 | 0.969–1.060 |
| 10,000 rows, 4 clients, delta writes/s | 188.4948 | 194.6947 | 248.8047 | 1.041 | 1.021–1.043 |
| 10,000 rows, 8 clients, consolidated writes/s | 178.2530 | 179.1222 | 253.5700 | 1.005 | 0.857–1.116 |
| 10,000 rows, 8 clients, consolidated read P99 (µs) | 475.1250 | 284.3330 | 135.2090 | 0.587 | 0.567–0.630 |
| 10,000 rows, 8 clients, consolidated read P50 (µs) | 29.5830 | 31.4790 | 14.4160 | 1.064 | 0.940–1.295 |
| 10,000 rows, 8 clients, consolidated write P95 (ms) | 15.9510 | 14.9688 | 4.0366 | 0.938 | 0.872–1.062 |
| 10,000 rows, 8 clients, consolidated peak RSS (MiB) | 11.9219 | 12.0469 | 7.7656 | 1.010 | 1.001–1.013 |
| 10,000 rows, 8 clients, delta writes/s | 177.8774 | 190.8232 | 253.5700 | 1.059 | 1.008–1.178 |
| 10,000 rows, 8 clients, delta read P99 (µs) | 402.5000 | 174.9580 | 135.2090 | 0.454 | 0.419–0.482 |
| 10,000 rows, 8 clients, delta read P50 (µs) | 23.5410 | 21.8335 | 14.4160 | 0.919 | 0.608–0.927 |
| 10,000 rows, 8 clients, delta write P95 (ms) | 15.9612 | 14.9717 | 4.0366 | 0.936 | 0.935–0.997 |
| 10,000 rows, 8 clients, delta peak RSS (MiB) | 10.7969 | 10.8906 | 7.7656 | 1.006 | 0.994–1.010 |
| 1,000 rows, 2 clients, consolidated writes/s | 170.1162 | 177.5109 | 253.3493 | 1.043 | 0.958–1.103 |
| 1,000 rows, 2 clients, delta writes/s | 170.1733 | 178.9687 | 253.3493 | 1.052 | 0.981–1.086 |
| 1,000 rows, first miss (ms) | 0.0777 | 0.0785 | 0.0061 | 1.010 | 0.949–1.028 |
| 10,000 rows, first miss (ms) | 0.4537 | 0.4430 | 0.0055 | 0.976 | 0.946–0.996 |
| 100,000 rows, first miss (ms) | 4.3674 | 4.3363 | 0.0080 | 0.996 | 0.983–0.996 |
| 1,000,000 rows, first miss (ms) | 46.7760 | 46.6217 | 0.0057 | 0.997 | 0.992–1.000 |
| 1,000,000 rows, later miss (µs) | 2.0000 | 1.9580 | 4.9580 | 0.916 | 0.102–0.979 |
| 1,000,000 rows, update prepare (ms) | 78.6510 | 77.0220 | 0.0248 | 0.980 | 0.979–0.989 |
| 1,000,000 rows, update durable (ms) | 16.8096 | 15.9036 | 11.8745 | 0.941 | 0.890–1.129 |
| 1,000,000 rows, peak RSS (MiB) | 14.4062 | 14.3750 | 9.4844 | 0.999 | 0.997–0.999 |

With eight clients on delta, all three read P99 ratios and all three write
throughput ratios favor the candidate. At two clients on the same 10,000-row fixture,
all three delta write throughput ratios favor the predecessor. At 1,000 rows,
the two-client delta ratios span 0.981 to 1.086. Consolidated
read P50 rises under eight clients even as P99 drops. Preserving both
directions matters because the writer rate includes physical barriers.
At one million rows the negative probe still validates the entire authoritative
relation. The later-miss metric uses the median of the next three probes of
the same missing pair on the same owner.

A positive @ref glifistore::DatabaseOptions::checkpoint_release_interval
schedules a complete two-root proof on eligible explicit checkpoints. Both
timing populations use the default of zero. The [maintenance model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-unreachable-space-release.md)
gives the frequency bound. The system trial includes the final checkpoint
and the composite fixture checks the reopened rows after mutation. The
protected performance gate is inconclusive on the recorded host.

## Dense leaves, terminal grouped JOIN and sparse release, 26 December 2026 {#performance_dense_leaves_fold_release}

[Native evidence](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/README.md) · [System matrix](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/results.md) · [Matched observations](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/paired-summary.csv).

Prior, candidate and reference cells show trial medians. Paired ratios use candidate divided by prior within each repetition before taking the median. Lower is better for time and memory. The reference column follows the matched external SQL engine where measured.

| Workload | Prior | Candidate | Reference | Paired ratio |
| --- | ---: | ---: | ---: | ---: |
| 10,000 × 30 default commit through checkpoint (ms) | 23.518 | 19.464 | 15.794 | 0.818 |
| 10,000 × 30 default peak RSS (MiB) | 11.578 | 11.516 | 8.078 | 0.995 |
| 100,000 × 30 default commit through checkpoint (ms) | 77.789 | 68.462 | 35.397 | 0.880 |
| 100,000 × 30 default peak RSS (MiB) | 13.969 | 13.891 | 9.344 | 0.996 |
| 400,000 × 30 default commit through checkpoint (ms) | 229.912 | 181.186 | 73.444 | 0.800 |
| 400,000 × 30 default peak RSS (MiB) | 14.062 | 14.062 | 9.641 | 1.002 |
| 1,000,000 × 30 default commit through checkpoint (ms) | 574.307 | 415.855 | 150.318 | 0.690 |
| 1,000,000 × 30 default peak RSS (MiB) | 14.125 | 14.078 | 9.734 | 1.000 |
| 1,000 delta grouped JOIN (ms) | 0.127 | 0.124 | — | 0.978 |
| 10,000 delta grouped JOIN (ms) | 2.663 | 2.169 | — | 0.817 |
| 100,000 delta grouped JOIN (ms) | 21.159 | 18.230 | — | 0.882 |
| delta, 1M × 30 SQL rows/s | 352,655.033 | 338,606.361 | 312,337.808 | 0.978 |
| delta, 1M × 30 commit plus checkpoint (ms) | 559.596 | 359.284 | 116.066 | 0.642 |
| delta, 1M × 30 process peak RSS (MiB) | 15.188 | 15.156 | 11.859 | 0.999 |
| delta, 10k, 8 readers (operations/s) | 449,463.749 | 448,254.511 | 360,391.560 | 0.999 |
| delta, 10k, 8 mixed clients (writes/s with checkpoint) | 200.598 | 182.096 | 251.517 | 0.908 |
| delta, 10k, 8 mixed clients read P99 (µs) | 366.500 | 353.375 | 138.875 | 0.988 |
| 1,000 consolidated grouped JOIN (ms) | 0.161 | 0.157 | — | 0.975 |
| 10,000 consolidated grouped JOIN (ms) | 2.835 | 2.372 | — | 0.844 |
| 100,000 consolidated grouped JOIN (ms) | 23.339 | 20.726 | — | 0.884 |
| consolidated, 1M × 30 SQL rows/s | 344,963.986 | 352,735.946 | 312,337.808 | 1.001 |
| consolidated, 1M × 30 commit plus checkpoint (ms) | 556.669 | 349.111 | 116.066 | 0.625 |
| consolidated, 1M × 30 process peak RSS (MiB) | 15.750 | 15.719 | 11.859 | 0.994 |
| consolidated, 10k, 8 readers (operations/s) | 355,622.420 | 363,262.781 | 360,391.560 | 1.013 |
| consolidated, 10k, 8 mixed clients (writes/s with checkpoint) | 178.163 | 178.197 | 251.517 | 1.000 |
| consolidated, 10k, 8 mixed clients read P99 (µs) | 446.250 | 491.000 | 138.875 | 1.189 |

The [607 accepted trials](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/README.md) include 355 system observations across 25 profiles. The 1M scale trial and the dedicated bulk probe use independent inputs and processes. In the scale trial, durable throughput reaches 301,881 rows/s in delta and 312,267 after consolidation, against 301,451 for the external reference. Delta ingestion alone slows by 4.0% when comparing separate medians. Delta writers under mixed load complete 9.2% fewer operations per second. Consolidated mixed read P99 rises from 446 to 491 µs. Native timing qualification is inconclusive on the recorded OS build.

### Cold composite keys and physical space

| Boundary | Prior | Candidate | Reference | Paired ratio |
| --- | ---: | ---: | ---: | ---: |
| 1M, reopen, first miss (ms) | 63.62671 | 47.68787 | 0.00575 | 0.75070 |
| 1M, reopen, later miss (µs) | 2.00000 | 1.83400 | 5.00000 | 0.97813 |
| 1M, canonical miss first, canonical miss (µs) | 162.41700 | 150.70900 | 68.20900 | 0.93124 |
| 1M, canonical miss first, first miss (ms) | 64.06992 | 47.62979 | 0.00583 | 0.74429 |
| 1M, canonical miss first, later miss (µs) | 1.91700 | 1.79200 | 5.04100 | 0.97763 |
| 1M, retained checkpoint, checkpoint warmup (ms) | 80.35533 | 80.10371 | 0.01329 | 0.99687 |
| 1M, retained checkpoint, first miss (ms) | 64.32450 | 47.33242 | 0.00579 | 0.73584 |
| 1M, retained checkpoint, later miss (µs) | 1.95800 | 1.91700 | 5.00000 | 0.97906 |
| 1M, reopen, UPDATE preparation (ms) | 80.540 | 79.804 | 0.026 | 0.993 |
| 1M, reopen, peak RSS (MiB) | 14.422 | 14.406 | 9.531 | 0.999 |
| 1M, canonical miss first, UPDATE preparation (ms) | 80.383 | 79.749 | 0.025 | 0.994 |
| 1M, canonical miss first, peak RSS (MiB) | 14.438 | 14.391 | 9.547 | 0.997 |
| 1M, retained checkpoint, UPDATE preparation (ms) | 0.114 | 0.116 | 0.021 | 1.018 |
| 1M, retained checkpoint, peak RSS (MiB) | 14.438 | 14.406 | 9.531 | 0.998 |

| Live rows | Logical MiB | Allocated before (MiB) | Allocated after (MiB) | Released (MiB) | Maintenance (ms) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 128 | 1.000 | 1.000 | 0.750 | 0.250 | 7.254 |
| 10,000 | 3.766 | 3.766 | 1.922 | 1.844 | 9.550 |
| 100,000 | 33.031 | 33.031 | 16.719 | 16.312 | 23.061 |
| 999,999 | 325.969 | 325.969 | 164.891 | 161.078 | 154.719 |

At one million rows the [bulk control](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/bulk-consumption-results.md) measures 415.855 ms with default placement and 487.043 ms with ordinary placement forced. Both include the explicit checkpoint. Process RSS spans the full trial. This single-writer comparison leaves concurrent durability and media qualification open.

The [terminal fold](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/grouped-join-results.md) retains one representative per group. Paired JOIN ratios span 0.817–0.978 across six cases with four pairs each. The process also runs four other queries, so its peak RSS cannot isolate the fold. The [first negative lookup after reopening](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-results.md) includes complete row validation for unproved absences. A [preceding miss](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-canonical-results.md) or [checkpoint admission](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-retained-checkpoint-results.md) can shift work outside UPDATE preparation.

[Explicit maintenance](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/sparse-release-results.md) pays for two reachability walks and a final barrier. Physical savings depend on filesystem allocation. Logical extent stays fixed. The prior arm checkpoints an idle seed, so a speedup ratio would compare different operations.

## Adaptive bounded group admission, checked census and broad projected JOINs, 23 December 2026 {#performance_adaptive_group_census_join}

The [new native qualification](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/README.md) and [complete report](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/results.md) retain 887 accepted observations. The ordinary system matrix contributes 355 observations across 25 profiles. Dedicated populations comprise 240 adaptive writer observations, 180 broad and narrow JOIN observations, 72 compound index observations and 32 reclamation observations. Eight additional alternating 1-GiB diagnostic observations are retained separately in the [large-data diagnostic report](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/large-diagnostic-results.md). The exact local predecessor production manifest is `297cc4a108455078b89fb259212ce25342cca2f5e17f910aa25864ab80859a8c` and the candidate production manifest is `f1f7b5b0ccaff973bc458acdda2ec828328689e54597be949cbe8123133c1f53`.

| Workload and boundary | Prior | Candidate | Reference |
| --- | ---: | ---: | ---: |
| 10k, 2 simultaneous bounded writers/s, checkpoint included | 168.8 | 303.0 | 253.2 |
| 10k, 4 simultaneous bounded writers/s, checkpoint included | 165.3 | 495.0 | 230.5 |
| 10k, 8 simultaneous bounded writers/s, checkpoint included | 164.5 | 899.5 | 241.6 |
| 10k, 8 writers with independent membership edits/s | 126.2 | 335.0 | 192.3 |
| 100k, 8 simultaneous bounded writers/s, checkpoint included | 151.6 | 603.5 | 235.5 |
| 100k, 8 writers with independent membership edits/s | 118.5 | 276.2 | 202.8 |
| 1M compound first UPDATE preparation, cold (ms) | 475.179 | 72.782 | 0.0217 |
| 1M compound complete checkpoint proof admission (ms) | 474.389 | 70.922 | 0.0120 |
| 100k broad delta JOIN, warm (ms) | 83.103 | 45.246 | 30.430 |
| 100k broad consolidated JOIN, warm (ms) | 91.369 | 50.529 | 30.430 |
| 100k broad JOIN attributed writes, eight calls (MiB) | 105.313 | 49.094 | 0 |
| 100k broad JOIN peak RSS delta (MiB) | 18.516 | 17.984 | 20.391 |
| 999,999 × 30 cold reclamation plus checkpoint (ms) | 399.392 | 101.761 | — |
| 999,999 × 30 changed-table reclamation plus checkpoint (ms) | 375.237 | 44.783 | — |
| 999,999 × 30 changed-table reclamation peak RSS (MiB) | 11.73 | 13.16 | — |
| 10k, 8 mixed clients (delta) writes/s with checkpoint | 181.22 | 195.84 | 251.92 |
| 10k, 8 concurrent readers (delta) operations/s | 446,050 | 440,999 | 357,448 |
| 1M × 30 delta SQL load (rows/s) | 352,527 | 352,874 | 311,406 |
| 1M × 30 delta commit plus checkpoint (ms) | 548.887 | 543.141 | 114.117 |
| 1M × 30 delta peak RSS (MiB) | 15.047 | 15.172 | 11.844 |
| 1M × 30 delta main extent (MiB) | 129.812 | 129.812 | 89.723 |
| 1M × 30 delta reopen (ms) | 0.385 | 0.325 | 1.017 |
| 1M × 30 delta repeated point lookup (µs) | 2.292 | 2.292 | 21.917 |
| 10k, 8 mixed clients (consolidated) writes/s with checkpoint | 185.61 | 183.55 | 251.92 |
| 10k, 8 concurrent readers (consolidated) operations/s | 361,008 | 366,126 | 357,448 |
| 1M × 30 consolidated SQL load (rows/s) | 355,434 | 349,578 | 311,406 |
| 1M × 30 consolidated commit plus checkpoint (ms) | 526.374 | 526.581 | 114.117 |
| 1M × 30 consolidated peak RSS (MiB) | 15.703 | 15.750 | 11.844 |
| 1M × 30 consolidated main extent (MiB) | 240.516 | 240.516 | 89.723 |
| 1M × 30 consolidated reopen (ms) | 0.395 | 0.380 | 1.017 |
| 1M × 30 consolidated repeated point lookup (µs) | 2.333 | 2.250 | 21.917 |

### Ordinary system matrix

The ordinary paired campaign retains the prior workload admission, explicit final-checkpoint boundaries and independent reference result oracle. These profiles exercise the ordinary database entry points. The dedicated simultaneous bounded writers use a different concurrency shape.

- **Delta**. The million-row SQL load measures 352,527.071→352,873.975 rows/s (paired ratio 1.007, reference 311,406.113 rows/s); commit plus checkpoint measures 548.887→543.141 ms (paired ratio 0.990, reference 114.117 ms). Eight read-only clients measure 446,049.662→440,999.139 operations/s (paired ratio 1.004, reference 357,448.294 operations/s), while the eight-client mixed profile measures 181.216→195.835 mutations/s (paired ratio 1.028, reference 251.922 mutations/s), with write P95 15.077→14.997 ms (paired ratio 0.995, reference 4.158 ms). The partitioned 1-GiB complete load measures 4.507→4.559 s (paired ratio 1.012, reference 6.623 s).
- **Consolidated**. The million-row SQL load measures 355,434.176→349,578.000 rows/s (paired ratio 0.982, reference 311,406.113 rows/s); commit plus checkpoint measures 526.374→526.581 ms (paired ratio 1.000, reference 114.117 ms). Eight read-only clients measure 361,008.285→366,125.654 operations/s (paired ratio 1.003, reference 357,448.294 operations/s), while the eight-client mixed profile measures 185.606→183.549 mutations/s (paired ratio 0.950, reference 251.922 mutations/s), with write P95 15.062→15.889 ms (paired ratio 1.006, reference 4.158 ms). The partitioned 1-GiB complete load measures 5.369→7.949 s (paired ratio 1.481, reference 6.623 s).

The single consolidated 1-GiB pair shows 5.369→7.949 s for complete load with almost identical attributed writes. Four alternating diagnostic pairs give a paired median of 0.995 (range 0.638–1.006) and identical median attributed writes of 4,496.750 MiB. The initial result remains recorded. The slowdown does not recur systematically in the diagnostic population.

The ordinary delta grouped JOIN control regresses at every scale. The 1k median changes 125.584→166.250 µs (paired ratio 1.324), 10k 2.647→3.054 ms (1.155), and 100k 20.279→24.105 ms (1.189, range 1.152–1.210) versus 23.534 ms for the reference. The 100k consolidated median is 22.259 ms versus 22.128 before. At 100k the complete delta analytical profile has identical attributed writes and a paired user CPU ratio of 1.058. The base-table grouped JOIN is distinct from the derived broad JOIN transfer. The cause of the recurring delta regression remains open. Ordinary mixed read P99 rises 333.125→363.625 µs in delta and 458.542→519.541 in consolidated (paired ratios 1.099/1.133). The 1k missing TEXT point P99 changes 2.791→6.250 µs and 2.417→5.583 µs, versus 7.958 µs for the reference. The full report preserves all other controls.

The [complete report](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/results.md) retains the full latency, tail, throughput, RSS, extent, CPU and attributed I/O tables. Process counters and physical media durability retain separate qualification obligations.

### Dedicated workload boundaries and remaining costs

The [adaptive writer campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/adaptive-group-results.md) exercises one, two, four and eight simultaneous clients and the exact individual and explicit group modes on the candidate. All eligible automatic eight-client waves produce four main mutation generations for 32 mutations without conflicts. The eight-client paired throughput ratios at 10k are 5.766 steady and 2.707 with membership edits, and 3.982/2.331 at 100k. Commit P99 paired ratios are 0.108/0.168 at 10k and 0.350/0.379 at 100k. At 100k, eight-client steady/stale RSS measures 14.95/15.22 MiB. Single-writer automatic/individual paired throughput ratios at 10k and 100k steady are 0.984 and 0.978. Single-writer 100k stale P99 rises 18.6% against the previous ordinary default, retaining the control cost of prospective participants and bounded collection.

The [compound reopen](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-results.md) and [retained-checkpoint control](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-results.md) show that the candidate reuses checked consecutive keys within immutable leaves, charging ordinary logical work, and verifies complete fixed-width BIGINT carriers without constructing all row values. At one million rows the cold first UPDATE preparation and rolled-back checkpoint admission paired ratios are 0.1532 and 0.1495. The first unproved missing-pair query still requires approximately 57.5 ms, versus 5.7 µs in the reference. The retained million-row DELETE durable control increases from 11.733 to 12.857 ms (1.153 paired ratio). Retained-checkpoint peak RSS is 14.375 MiB against 14.344, and attributed writes remain 219.711 MiB.

The [projected JOIN campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/join-pipeline-results.md) transfers the completed private operand once. Broad 100k delta/consolidated warm paired ratios are 0.546/0.554. Cold broad latencies fall from 89.482 to 48.083 and 90.703 to 53.904 ms. At 100k the broad consolidated RSS falls from 18.719 to 18.328 MiB against 20.391, and both layouts reduce attributed writes over eight calls from 105.313 to 49.094 MiB. The reference remains faster for the 100k broad query, while the 1k broad delta warm candidate measures 275.5 µs against 305.5 µs for the reference. Narrow controls retain the prior selective route and a small 1k delta warm increase remains recorded.

The [dense reclamation campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-results.md) verifies identical canonical final native bytes, equal selected credits and pinned-reader rejection. At 999,999 rows by thirty columns the paired cold and changed-table latency ratios are 0.255 and 0.119, and CPU ratios are 0.214 and 0.094. Their peak RSS changes 10.36→11.75 MiB and 11.73→13.16 MiB. The [small diagnostic](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-small-results.md) retains four additional alternating 128-row pairs with a median paired cold ratio of 1.124 and unchanged attributed writes. Durable generation-ordered retirement remains open.

Final Release, ASan/UBSan and native coverage each pass 131/131 integrated tests and both installed consumers pass. ThreadSanitizer initially passes 50/51 cases with one 60-second timeout during concurrent verification. All 16 affected engine cases pass on the final corrected source. The isolated deadline-bound rerun passes both its formatting fixture and the previously timed-out case in 46.88 seconds. No race diagnostics occur. All enabled native static-analysis targets pass after a test-only constant correction. Bounded sanitizer fuzzing completes 10,481 executions without failure artifacts.

The [reproduction commands](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/reproduction-measurements.sh) bind exact source manifests, compile and link identities and the admitted profiles. The protected performance gate requires macOS build 26B131 while this host reports build 26C91; the local native evidence remains a separate qualification record.

## Automatic bounded redo, sparse compound preparation and typed projected ranges, 23 December 2026 {#performance_sparse_pair_typed_range}

The [preceding native qualification](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/README.md) and [complete report](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/results.md) retain 759 accepted observations: the 355-observation ordinary matrix across 25 profiles, 144 dedicated commit observations, 72 compound index observations, 180 projected-range and JOIN observations and eight alternating 1-GiB diagnostics. The predecessor is `189874f1e7c71f7783b82c4f9c540b000d3f7851` and the candidate production manifest is `297cc4a108455078b89fb259212ce25342cca2f5e17f910aa25864ab80859a8c`.

| Workload and boundary | Prior | Candidate | Reference |
| --- | ---: | ---: | ---: |
| 10k delta, 24 independent writes complete (ms) | 288.199 | 155.408 | 99.191 |
| 100k consolidated, 24 independent writes complete (ms) | 421.000 | 301.104 | 96.336 |
| 1M retained-checkpoint compound UPDATE preparation (µs) | 695,739.917 | 107.083 | 20.625 |
| 1M retained-checkpoint compound DELETE preparation (µs) | 705,543.750 | 107.250 | 22.916 |
| 1M compound UPDATE durable plus checkpoint (ms) | 21.472 | 14.512 | 11.020 |
| 1M compound DELETE durable plus checkpoint (ms) | 16.842 | 11.905 | 10.949 |
| 100k delta narrow ordered projection, warm (µs) | 6,218.167 | 20.625 | 16.292 |
| 100k consolidated narrow ordered projection, first call (ms) | 10.745 | 9.077 | 0.052 |
| 100k consolidated projected JOIN, first call (ms) | 10.512 | 9.391 | 0.097 |
| 10k, 8 mixed clients, delta writes/s with final checkpoint | 86.12 | 166.17 | 232.62 |
| 10k, 8 mixed clients, consolidated writes/s with final checkpoint | 82.10 | 171.24 | 232.62 |
| 10k, 8 concurrent readers, delta operations/s | 448,746 | 449,817 | 362,251 |
| 1M × 30 delta SQL load (rows/s) | 354,771 | 355,265 | 309,890 |
| 1M × 30 consolidated SQL load (rows/s) | 353,964 | 353,375 | 309,890 |
| 1M × 30 delta commit plus checkpoint (ms) | 518.692 | 532.926 | 113.309 |
| 1M × 30 consolidated commit plus checkpoint (ms) | 527.910 | 514.523 | 113.309 |
| 1M × 30 delta peak RSS (MiB) | 14.953 | 15.078 | 11.969 |
| 1M × 30 consolidated peak RSS (MiB) | 15.469 | 15.656 | 11.969 |
| 1M × 30 delta main extent (MiB) | 129.812 | 129.812 | 89.723 |
| 1M × 30 consolidated main extent (MiB) | 240.516 | 240.516 | 89.723 |
| 1M × 30 delta reopen (ms) | 0.335 | 0.297 | 1.006 |
| 1M × 30 consolidated reopen (ms) | 0.373 | 0.372 | 1.006 |
| 1M × 30 delta repeated point lookup (µs) | 2.625 | 2.292 | 22.000 |
| 1M × 30 consolidated repeated point lookup (µs) | 2.667 | 2.750 | 22.000 |

The [small-checkpoint campaign](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/small-checkpoint-results.md) measures acknowledgement and complete retirement under automatic default, forced immediate, explicit deferred and reference controls. The 24-write complete paired ratios are 0.541/0.533 at 10k and 0.596/0.702 at 100k (delta/consolidated). Median acknowledgement ratios are 0.358/0.358/0.355/0.353; P99 ratios are 1.080/1.031/1.119/1.196. The isolated 10k delta complete commit control and 1k × 3 small bulk control increase by 4.3% and 5.7% respectively. Medium fallback is near unchanged. Main extent increases approximately 0.36 MiB over 24 mutations, with stable RSS and slightly lower attributed writes. Three independent stopped/killed child witnesses preserve exact acknowledged values and retire their WAL on reopen.

The [cold compound](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-results.md) and [retained-checkpoint](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-retained-checkpoint-results.md) profiles extend to one million rows. The already verified predecessor admits paired preparation ratios 0.0001540 (UPDATE) and 0.0001526 (DELETE), while exact cold UPDATE remains 478.467 ms and the independently measured checkpoint warmup 480.781 ms. The cold first missing-pair SELECT remains 61.764 ms, with repeated misses at 2.041 µs. The retained million-row profile reduces attributed writes 377.012→219.711 MiB, retains 14.422 MiB peak RSS against 9.531, and increases final main extent by a single 16 KiB page to 84.063 MiB against 29.387. The preparation measurements exclude the durable commit interval, which is independently recorded above.

The [projected dense ranges](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/join-pipeline-results.md) improve the warm delta narrow ordered projection by a 300.5× paired factor at 100k. Consolidated cold ordered and two-lane JOIN improve 15.5% and 9.0%, with substantial cold verification costs remaining. Broad warm JOIN remains 83.281/90.567 ms versus 30.398, with peak RSS 18.484/18.734 MiB versus 20.422. Narrow 1k delta first ordered calls and full-width narrow warm JOIN controls show small latency increases. All exact query results and measured controls remain in the report.

The ordinary million-row thirty-column load and durable publication are reported separately. Complete durable loading is 298,813/299,009 rows/s versus 299,378 before separate consolidation, which leaves overall consolidated load throughput at 224,022 rows/s. Eight mixed clients improve checkpoint-inclusive write throughput by paired factors 2.081/2.077, with write P95 increasing to 16.021/16.151 ms versus 6.082. Eight consolidated readers reach 363,577 operations/s versus 362,251. The earlier reader-lane bitmap experiment was discarded after its saturated P99 regression; the qualified prior admission remains.

The ordinary consolidated 1-GiB pair shows 4.835→7.701 s for complete load. The [four alternating diagnostic pairs](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/large-diagnostic-results.md) yield a median paired ratio of 0.997 (range 0.794–1.079) with essentially identical attributed writes. The initial slowdown remains recorded and does not recur systematically.

Final Release, ASan/UBSan and coverage each pass 131/131 integrated tests; both installed consumers pass. ThreadSanitizer passes all 51 integrated cases and the final comparison/format subset. All enabled native static-analysis targets pass. Bounded fuzzing completes 10,515 executions without failure artifacts. The protected performance gate remains inconclusive on host 26C91 versus required 26B131, and physical media qualification remains open.

## Consuming bulk COW, bounded erasure, compound publication and projected ranges, 23 December 2026 {#performance_erasure_range_bulk}

The [preceding native qualification](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/README.md) and [complete report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/results.md) retain 765 accepted observations, including the 355-observation ordinary matrix across 25 profiles, 402 dedicated observations and eight alternating 1-GiB diagnostic observations. The predecessor is `88e0d233f87a8a6aced32d72fda8927cdc5b089a` and the candidate production manifest is `86eb584f362e50c4515c1c225589b4af52970d489d2eab086289659bf08392ba`.

| Workload and boundary | Prior | Candidate | Reference |
| --- | ---: | ---: | ---: |
| Bulk 1M × 30 commit plus checkpoint (ms) | 693.712 | 555.306 | 144.821 |
| Bulk 1M × 30 attributed commit writes (MiB) | 547.191 | 368.617 | 123.469 |
| 100k, eight writers, disjoint mixed UPDATE/DELETE/s with checkpoint | 127.22 | 451.02 | 235.36 |
| Same with independent membership changes | 88.49 | 246.09 | 192.64 |
| 100k compound canonical first miss (µs) | 5,542.083 | 142.833 | 24.500 |
| 100k compound key-changing UPDATE, durable (ms) | 46.819 | 17.151 | 10.865 |
| 100k compound DELETE, durable (ms) | 53.353 | 14.450 | 10.012 |
| 100k narrow consolidated JOIN warm (µs) | 13,622.666 | 82.917 | 30.791 |
| 100k two-lane consolidated JOIN warm (µs) | 8,483.500 | 62.208 | 29.875 |
| 100k narrow consolidated ordered projection warm (µs) | 9,030.583 | 43.792 | 14.667 |
| Ordinary 1M × 30 delta SQL load (rows/s) | 348,887 | 352,933 | 313,288 |
| Ordinary 1M × 30 delta commit plus checkpoint (ms) | 575.955 | 519.775 | 115.588 |

The [bulk campaign](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/bulk-consumption-results.md) measures the explicit ordinary and COW controls as well as native default admission. At 400k and 1M, automatic COW transfers a 160-byte WAL marker and reads no WAL payload. Million-row default paired durable ratio is 0.798 and write ratio 0.674, with RSS 14.016 MiB versus 9.672 for the reference. The 10k default has a paired durable ratio of 1.083 with the same ordinary bytes. The forced ordinary and explicit COW arms preserve their separate boundaries.

The [structural writer campaign](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/erasure-results.md) verifies all 48 candidate observations without conflict. At 100k and eight writers, the grouped COW steady and stale paired throughput ratios against the prior are 3.300 and 2.023. Group-deferred reaches 1.916 and 1.258 times the reference throughput, with peak RSS 14.92/15.23 MiB against 9.52/9.50 MiB. The ordinary mixed-client workload remains at 88.50/85.41 writes/s versus 249.51.

The [compound reopen](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-results.md) and [canonical construction](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-canonical-results.md) profiles verify the distinct first-miss boundaries. The 100k mutation extent decreases 17.063 to 8.750 MiB, and attributed writes 65.770 to 41.035 MiB. RSS is 14.375 MiB versus 9.547. Reopen first miss remains 5.730 ms, and private UPDATE/DELETE preparation remains 110.253/70.204 ms. The canonical 100k load and preparation increases remain recorded.

The [projected dense ranges](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/join-pipeline-results.md) campaign measures consolidated warm paired gains of 164.3×, 136.4× and 206.5× for six-lane JOIN, projected two-lane JOIN and direct narrow ordered projection. Cold proof acquisition and ordinary delta direct ordering retain scan costs. Broad warm JOIN measures 83.701/88.809 ms versus 30.110, with peak RSS 18.469/18.688 MiB versus 20.391 and 105.313 MiB of scratch writes over eight calls.

The ordinary million-row consolidated load reaches 356,266 rows/s and commit plus checkpoint 511.906 ms. Peak RSS is 14.938/15.391 MiB versus 11.859, file extent 129.812/240.516 MiB versus 89.723, reopen 0.391/0.373 ms versus 1.046 and repeated point lookup 2.625/2.458 µs versus 21.583. Eight concurrent readers reach 451,657/369,211 op/s versus 370,830. The single 1-GiB consolidated pair observes 4.749→7.235 s. Four additional [diagnostic pairs](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/large-diagnostic-results.md) yield a median paired ratio of 1.015 for load with nearly identical attributed bytes, and the initial slowdown does not recur systematically.

Final Release, ASan/UBSan and coverage each pass 131/131 tests; both installed consumers pass. ThreadSanitizer passes all 51 integrated tests and the supplemental mixed structural schedule witnesses. All enabled native static-analysis targets pass. Bounded fuzzing completes 10,769 executions without failure artifacts. The protected performance gate remains inconclusive on host 26C91 versus required 26B131.

## Bounded primary predicates, installed retirement, pair index and JOIN pipelines, 23 December 2026 {#performance_bounded_predicates}

The [qualification record](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/README.md) binds the exact prior revision
`e4eaa61778a197b414dfc7f7d25bacf2b0c3286d` and candidate source manifest
`21e5c1172b0c652d042e85d1b614a1a5b237b307006d414f65f5f49db6be5854`.
The [complete report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/results.md) contains 621 accepted observations:
355 ordinary system measurements over 25 profiles, 258 dedicated measurements,
and eight additional alternating 1-GiB diagnostic observations.

| Workload and boundary | Prior | Candidate | Reference |
| --- | ---: | ---: | ---: |
| 100k × 30 bulk deferred acknowledgement (ms) | 83.092 | 75.313 | 8.566 |
| 1M × 30 COW deferred commit plus checkpoint (ms) | 570.40 | 561.88 | 154.75 |
| 100k × 3 per table, eight writers, disjoint range UPDATE/s including final checkpoint | 76.00 | 367.52 | 254.43 |
| Same with independent membership changes (UPDATE/s) | 62.11 | 218.63 | 206.99 |
| 100k compound primary hits (µs) | 27.604 | 15.709 | 7.104 |
| 100k compound first miss (ms) | 13.245 | 5.722 | 0.0077 |
| 100k compound repeated miss (µs) | 12,663 | 1.625 | 5.084 |
| 100k broad three-table JOIN warm delta (ms) | 112.357 | 83.902 | 30.313 |
| 100k broad three-table JOIN warm consolidated (ms) | 117.917 | 89.418 | 30.313 |
| 1M × 30 ordinary delta SQL load (rows/s) | 356,852 | 350,472 | 312,022 |
| 1M × 30 ordinary delta commit plus checkpoint (ms) | 602.433 | 579.702 | 113.753 |

The [bulk report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/bulk-retirement-results.md) measures acknowledgement and
retirement separately. The million-row COW deferred paired durable ratio is
1.023; the small and medium acknowledgement improves, with no systematic
million-row improvement. At one million rows the metadata marker is 160 bytes
and the ordinary deferred record is 187,248,256 bytes.

The [bounded predicates report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/predicate-results.md) verifies three hits
and three absences per UPDATE on two tables. All 48 candidate observations have
zero conflicts. With 100k rows and eight writers in the steady workload, the
same-mode grouped COW rate rises to 310.71 UPDATE/s (4.088 paired ratio).
The deferred profile reaches 367.52 UPDATE/s (1.479 paired ratio against the
reference). The stale profile has 218.63 UPDATE/s versus 206.99. Four update
generations replace 32 per test; peak RSS is 15.06/15.33 MiB versus 10.00/10.02.
Single-writer and ordinary mixed service gaps remain. The ordinary eight-client
mixed service measures 88.77/90.77 write operations per second versus 250.06.

The [compound index report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/pair-results.md) distinguishes first and
subsequent absence queries. At 100k rows, post-mutation main extent shrinks
25.391 to 17.063 MiB, and attributed writes 90.520 to 65.770 MiB. The durable
DELETE time increases 48.485 to 54.107 ms with its conservative predecessor
census; the first negative query still requires authoritative traversal.

The [JOIN report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/join-pipeline-results.md) records 90 native observations.
At 100k broad, paired warm ratios are 0.746 delta and 0.766 consolidated;
eight query scratch writes decrease from 203.313 to 105.313 MiB in both layouts.
Peak RSS is 18.469/18.641 MiB versus 20.375. The selective consolidated warm
query at 100k remains 13.550 ms. Across the ordinary analytic workload, peak
RSS decreases 37.438 to 28.797 MiB in delta and 37.688 to 29.141 MiB in
consolidated, versus 26.562 MiB.

The ordinary million-row consolidated load is 348,782 rows/s; commit and
checkpoint take 593.037 ms. Peak RSS is 15.141/15.719 MiB versus 11.812 and
file size 129.812/240.500 MiB versus 89.723. The initial single 1-GiB delta
load pair measures 4.366→7.410 s. Four additional alternating diagnostic
pairs yield a median ratio of 0.997 for complete load with identical bytes
written in every pair. The initial slowdown remains recorded and does not
recur systematically. [Large diagnostic](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/large-diagnostic-results.md).

Native Release, ASan/UBSan and coverage each pass 129/129 tests; both installed
consumers pass. ThreadSanitizer passes all 49 inventory cases and two exact
range group-deferred witnesses. All enabled native static-analysis targets
pass. The fuzz harnesses complete 10,563 bounded runs without failure artifacts.
The protected gate is inconclusive on host 26C91 versus required 26B131.

## Deferred home checkpoints, independent exact-hit groups, mixed placement and physical pair indexing, 23 December 2026 {#performance_deferred_home}

The measured predecessor is `44b885394fc28fb303d2b00d9f654b9938e2e2eb`
with source manifest
`a55e0463409037002e3cfbc0770bb54b14e06684e746108b522c0718fe96086b`.
The candidate source manifest is
`86ff91fc93eede87fb14e508849500ccdbb99b86996bfc824f88c236402b5d9f`.
The campaign includes 355 ordinary system observations across 25 profiles,
200 dedicated multi-table writer observations, 24 mixed-coordinate placement
observations and 27 composite-index observations, for 606 accepted timings.
The [qualification record](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/README.md)
and [complete system report](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/results.md)
retain the exact reproduction boundaries, paired spreads, telemetry,
source and binary identities. All measured arms use native Release
on Apple M4 arm64, 16 GiB RAM and macOS 27.3.1 (26C91).

| Indicator | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Eight readers (op/s) | 452,234 → 447,813 | 366,609 → 362,569 | 363,048 |
| Eight mixed clients, writer (op/s) | 91.31 → 91.28 | 90.27 → 92.61 | 250.23 |
| 100k analytical grouped JOIN P50 (ms) | 19.944 → 19.586 | 22.139 → 22.363 | 23.627 |
| 100k analytical three-table JOIN P50 (µs) | 81.042 → 85.917 | 122.375 → 120.583 | 48.250 |
| 100k analytical nonindexed order P50 (ms) | 22.860 → 22.927 | 25.216 → 25.203 | 33.852 |
| 1M × 30 SQL load (rows/s) | 351,289 → 357,604 | 350,236 → 357,346 | 313,204 |
| 1M × 30 commit + checkpoint (ms) | 565.312 → 577.641 | 585.811 → 594.486 | 114.163 |
| 1M × 30 main file (MiB) | 129.812 → 129.812 | 240.500 → 240.500 | 89.723 |
| 1M × 30 peak RSS (MiB) | 14.906 → 15.000 | 15.562 → 15.594 | 11.891 |
| 1M × 30 reopen (ms) | 0.380 → 0.374 | 0.381 → 0.330 | 0.952 |
| 1M × 30 warm point P50 (µs) | 2.209 → 2.250 | 2.167 → 2.209 | 21.459 |

The ordinary system matrix retains default synchronous durable settings.
Its mixed writer throughput remains below the reference and the large
commit/checkpoint medians increase. Mixed read P99 reaches 344.875
and 426.750 µs against 110.417 µs. First filtered SUM at one million rows
takes 82.829 and 75.197 ms against 59.850 ms. The single-pair 1 GiB
consolidated load rises from 4.896 to 7.323 s against 6.730 s, while its
scan moves from 396.080 to 399.082 ms against 426.773 ms. These
single-observation controls require repetition. The 100k analytical
peak RSS remains 37.438 and 37.703 MiB against 26.547 MiB. The optional
group and deferred measurements below retain their distinct admitted
boundaries.

### Independent exact-hit publication and deferred home checkpoint

The dedicated two-table campaign accepts 200 observations across eight
fixtures, five durable mode/reference arms and five repetitions. Each
fixture has two tables of three BIGINT columns and 32 independent exact
primary-key UPDATEs. The stale-membership scenario inserts into one table
and deletes from the other after each preparation round. The complete
measurement includes preparation, these structural changes when admitted,
acknowledgement and an explicit final checkpoint. Every cell is verified
against the independent oracle before and after reopen outside the timed
boundary. The optional group-deferred profile also enables COW fallback
for publications outside the bounded deferred-redo window.

| Rows/table, writers, membership | Prior group+COW (UPDATE/s) | Candidate group+COW (UPDATE/s) | Candidate group-deferred (UPDATE/s) | Reference (UPDATE/s) |
| --- | ---: | ---: | ---: | ---: |
| 10k, 8, steady | 86.70 | 550.01 | 725.90 | 235.21 |
| 10k, 8, stale | 72.50 | 223.38 | 347.87 | 197.04 |
| 100k, 8, steady | 76.49 | 328.06 | 377.98 | 248.72 |
| 100k, 8, stale | 65.95 | 170.86 | 240.38 | 204.08 |
| 100k, 1, steady | 75.82 | 77.45 | 139.74 | 236.97 |
| 100k, 1, stale | 27.82 | 27.14 | 52.62 | 85.92 |

At 100k steady with eight writers, the same-mode median paired throughput
ratio is 4.239×. Deferred home checkpoint adds a median paired 1.157×
over candidate group+COW and reaches 1.517× relative to the reference.
The stale eight-writer same-mode ratio is 2.601×; deferred mode reaches
1.163× relative to the reference. All stale candidate observations have
zero UPDATE conflicts, compared with 32 in the preceding group+COW arm.
The eight-writer candidate publishes four UPDATE generations for the 32
updates; intervening structural publications in stale scenarios are counted
separately. Singleton throughput remains below the reference.

At 100k with eight steady writers, the deferred mode admits 410.87 UPDATE/s
through acknowledgement and 377.98 UPDATE/s through the explicit checkpoint,
which takes 6.790 ms. It holds a median 144 KiB of redo immediately before that
checkpoint. Peak RSS is 15.00 MiB versus 9.97 MiB for the reference and
15.02 MiB for candidate group+COW, including fixture construction. The stale
case holds 192 KiB of redo; peak RSS is 15.28 MiB against 9.95 MiB.
Reference commit-only latency has a distinct boundary because its transaction
preparation occurs within its serialized submission gate. The
[multi-table report](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-results.md)
and [paired ratios](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-ratios.csv)
retain all modes and exact clocks. General predicate and absence validation
and a background checkpoint policy remain open.

### Mixed-coordinate incremental column groups

The matched campaign accepts 24 observations over four shapes and three
pairs each. Both revisions enable explicitly prepared consolidation with
ordinary durability. The measured second consolidation follows an append
of 32 rows to an eight-column typed segment comprising BIGINT primary key,
nullable BOOLEAN and DECIMAL, DATE, TIMESTAMP, TIME, year-month interval
and one wholly NULL BIGINT column. Setup and the append remain outside
the timed boundary. The reopened oracle verifies all cells and stable
identities; the independent locator walk evaluates every row version,
logical revision, retained index and group reference.

| Final rows | Consolidation before → after (ms) | Appended pages before → after | Process-attributed writes before → after (MiB) | Peak RSS before → after (MiB) | Clean groups retained |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 7,199, geometry-crossing full rebuild | 22.839 → 15.911 | 43 → 43 | 1.902 → 1.945 | 11.406 → 13.688 | 0/3 |
| 10,000 | 24.856 → 14.483 | 55 → 10 | 2.484 → 0.305 | 11.906 → 11.859 | 5/5 |
| 100,000 | 153.828 → 36.807 | 488 → 11 | 29.891 → 0.379 | 14.609 → 16.781 | 55/55 |
| 1,000,000 | 1,350.034 → 247.518 | 4,838 → 11 | 302.516 → 0.238 | 14.672 → 17.031 | 558/558 |

At one million rows every original row version remains unchanged. The
median paired latency ratio is 0.182×. The complete retained tile validation
still visits the clean groups, preserving the original reached-corruption
and canonical byte charges. Scratch and new group encoding are confined
to the dirty group. Mixed preparation and RSS regressions remain visible
in the geometry fallback and at the larger scales. The peak includes
setup and the measurement of attributed process writes concerns the
specified interval. Variable-width and approximate column codecs,
mixed UPDATE placement and adaptive scheduling remain further work.
[Complete mixed-coordinate results](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-results.md).

### Physical two-BIGINT primary index

The dedicated index campaign accepts 27 observations over three scales,
three arms and three matched repetitions. The fixture has three nonnullable
BIGINT columns, a declared two-member primary key in the order (b,a), and
strictly increasing seed tuples. A durable load and checkpoint precede close
and reopen. The probe warms one hit, measures 32 distinct successful
point lookups and four absent trailing coordinates, then prepares a
key-changing UPDATE and DELETE, each with a separate durable commit and
checkpoint. The complete final relation is verified outside those intervals.

| Rows | Exact hit before → after (µs) | Reference hit (µs) | Miss before → after (ms) | Reference miss (ms) |
| ---: | ---: | ---: | ---: | ---: |
| 1,000 | 389.000 → 25.708 | 5.855 | 0.391 → 0.148 | 0.0051 |
| 10,000 | 3,806.646 → 27.250 | 7.146 | 3.793 → 1.296 | 0.0052 |
| 100,000 | 37,069.438 → 27.417 | 7.000 | 36.950 → 12.608 | 0.0056 |

At 100k the ratio of the prior and candidate hit medians is approximately
1,352×. The candidate latency remains about 3.92× the reference.
The absent tuple requires the ordinary complete checked absence path.
The larger physical keys increase load latency from 87.545 to 100.960 ms
against 77.745 ms and file extent from 5.797 to 8.500 MiB against 2.875 MiB.
The key-changing UPDATE preparation rises from 83.816 to 112.527 ms against
0.0203 ms; its separate durable stage rises from 39.468 to 49.036 ms against
11.792 ms. DELETE's durable stage rises from 33.456 to 44.097 ms against
10.903 ms. Peak process RSS changes from 13.984 to 14.141 MiB against
9.500 MiB. A generalized proof of tuple absence, prefix and range strategies,
incremental tuple mutations and secondary index DDL retain separate
admission obligations. [Full index results](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-results.md).

## Checked catalog census, counted directories, packed JOIN rows and incremental reachability, 23 December 2026 {#performance_checked_rank}

The paired predecessor is `4cf2405963b5f9bee1638f368d498d20704279dd`
with source manifest
`03cb8455b8835d6cda4e4092e36f6869c8f3e2c5dac52957dcbc3e8f6bf76d0a`.
The measured candidate source manifest is
`e09013a0a47f134c63c341ff4b1ebe2ed74ae6a97ca7031f5c4db53e9e0fe2a8`.
The ordinary system matrix independently accepts 355 observations across
25 profiles and replays all 3,386 statistics on Apple M4, arm64, 16 GiB
and macOS 27.3.1 (26C91). The
[qualification record](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/README.md)
and @ref performance_results "complete results" retain the measured
boundaries, independent oracles, paired ratios and raw process telemetry.

| Indicator | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Eight readers (op/s) | 446,398 → 455,829 | 368,232 → 355,968 | 354,676 |
| Eight mixed clients, writer (op/s) | 85.65 → 87.99 | 93.26 → 85.67 | 251.88 |
| 100k analytical grouped JOIN P50 (ms) | 20.65 → 20.06 | 22.99 → 21.43 | 23.56 |
| 100k analytical three-table JOIN P50 (µs) | 117.50 → 92.83 | 132.67 → 130.42 | 66.29 |
| 100k analytical nonindexed order P50 (ms) | 22.99 → 23.28 | 25.27 → 25.38 | 34.31 |
| 1M × 30 SQL load (rows/s) | 351,746 → 353,613 | 353,587 → 353,685 | 310,299 |
| 1M × 30 commit + checkpoint (ms) | 575.24 → 574.64 | 580.94 → 584.37 | 113.79 |
| 1M × 30 main file (MiB) | 129.797 → 129.812 | 240.469 → 240.500 | 89.723 |
| 1M × 30 peak RSS (MiB) | 15.203 → 14.984 | 15.844 → 15.609 | 11.953 |
| 1M × 30 reopen (ms) | 0.385 → 0.380 | 0.374 → 0.398 | 1.052 |
| 1M × 30 warm point P50 (µs) | 2.292 → 2.583 | 2.250 → 2.250 | 21.958 |

This system matrix retains the ordinary durable settings. Mixed
writer throughput and first filtered SUM remain important gaps. The
single-pair 1 GiB consolidated load changes from 5.491 to 7.774 s
against 6.858 s, and its scan from 414.083 to 360.384 ms against 473.776 ms.
These single observations require additional pairs to characterize a
distribution. The counted directory format introduces a slightly larger
branch record and a lower internal fanout, with the measured main-file
extents reported above.

### Cold preparation and concurrent durable publication

The native witness verifies 2,048 sorted keys against four index pages.
The ordinary checked census requests 4,100 physical index reads and the
candidate requests four. The cold SQL preparation requests six. Reverse
encounter order retains the final complete index walk and requests eight
index reads in the census. The exact logical work quota and rejection
boundary are exercised independently.

| Rows, writers, mode | First preparation before → after (ms) | Complete throughput before → after (op/s) | Reference (op/s) |
| --- | ---: | ---: | ---: |
| 10k, 8, group + COW | 81.181 → 2.462 | 336.04 → 559.92 | 235.40 |
| 100k, 8, ordinary | 818.851 → 21.064 | 41.28 → 86.29 | 249.77 |
| 100k, 8, group + COW | 818.365 → 20.378 | 69.91 → 544.31 | 249.77 |
| 100k, 1, group + COW | 817.340 → 20.280 | 42.77 → 80.88 | 261.59 |

The dedicated matched campaign accepts 100 observations and retains the
same 64 edits, durability, reference acknowledgement boundary and final
checkpoint. The eight-participant group+COW mode publishes eight physical
generations in both revisions. At 100k the first-round max median
improves 40.2× and paired complete throughput improves 7.813×, with a
2.136× paired ratio to the reference. Attributed writing remains 1,998,848
bytes, peak RSS changes from 14.688 to 14.781 MiB. Single-participant
throughput and the warmed 100k singleton group preparation remain gaps;
its P50 increases from 108.25 to 178.75 µs. The optional group/COW
measurement concerns exact compatible writer histories under the same mode.
The cold census still validates every row and the complete index closure;
the persistent incrementally maintained catalog extent remains open.

### Counted row-directory paths on fragmented RowIds

The independent rank campaign accepts 45 observations across 10k, 100k
and 1M input rows with three nonnullable BIGINT columns. Each dataset
contains five tombstones before the timed sequence. Four point and four
four-key range UPDATEs exercise variable logical work in separate
transactions, each with a durable commit and explicit checkpoint. The
reopened oracle verifies every live cell in bounded windows of at most
100,000 rows outside the timed interval.

| Workload, input rows | Preparation before → after (ms) | Four operations before → after (ms) | Reference, four operations (ms) |
| --- | ---: | ---: | ---: |
| 10k, point | 5.392 → 0.088 | 69.269 → 42.980 | 46.988 |
| 100k, point | 45.680 → 0.091 | 235.313 → 46.018 | 47.963 |
| 1M, point | 460.006 → 0.101 | 1,947.637 → 44.995 | 46.790 |
| 10k, range | 7.089 → 0.190 | 89.900 → 44.942 | 47.016 |
| 100k, range | 64.034 → 0.174 | 450.763 → 47.870 | 48.010 |
| 1M, range | 636.942 → 0.220 | 3,986.541 → 45.922 | 48.013 |

At 1M the range profile reduces main-file growth from 318,701,568 to
458,752 bytes and attributed writes from 1,172,996,096 to 737,280 bytes.
Peak process RSS remains 14.438 MiB versus 9.359 MiB for the reference.
Matched total speedups reach 42.57× for point and 86.76× for range.
Reference pure preparation in these cases is still lower (approximately
13 and 18 µs). The complete durable boundary benefits from avoiding full
reconstruction and issues fewer bytes. This qualification concerns
admitted warm unary BIGINT exact ranked equality and bounded key intervals.

### Packed relational rows and incremental reclamation

The independent packed JOIN campaign accepts 175 observations with
separate seed preparation, matched copied inputs and complete cell and
label checks. At 100k, a repeated 32-row narrow window improves from
22.71 to 15.62 µs in delta and 22.42 to 15.67 µs in consolidated against
17.62 µs. A 4,096-row wide result at 10k improves from 7.496 to 4.509 ms
and 7.549 to 4.692 ms against 0.726 ms. Attributed writes decline from
6.56 to 4.30 MiB for the whole measured query process, including the first
call, two warmups and seven timed calls; setup is separate. At 100k the
same wider profile improves from 12.826 to
10.337 ms and 15.868 to 12.600 ms against 0.726 ms; the work of general
relational binding, planning and materialization remains significant.
The 100k cold narrow calls take 6.789 and 9.656 ms against 66.33 µs.
The repeated narrow profile's peak RSS changes from 7.344 to 7.422 MiB
and 7.578 to 7.688 MiB against 6.547 MiB. Wider 100k peak RSS changes
from 8.719 to 8.641 MiB and 8.906 to 8.859 MiB against 7.172 MiB.

Reclamation accepts 40 matched observations on identical durable input
images, with every reopened cell and the final main-file and WAL bytes
checked independently. The 999,999-row fixture leaves room for the
auxiliary table's cells within the catalog cell cap. The separate ordinary
system matrix retains the exact 1M × 30 scale.

| Rows × 30 columns | First census before → after (ms) | Census after disjoint mutation before → after (ms) | Reclaimed pages, second census |
| --- | ---: | ---: | ---: |
| 128 | 21.507 → 19.212 | 12.735 → 13.537 | 73 |
| 10,000 | 24.149 → 24.142 | 16.651 → 12.642 | 73 |
| 100,000 | 56.354 → 59.512 | 51.593 → 14.565 | 73 |
| 999,999 | 398.238 → 392.235 | 392.098 → 13.655 | 73 |

The owner-local proof reuses exact unchanged qualified table subgraphs
after a disjoint publication. The 999,999-row second census gives a
substantial reduction while preserving the original graph and allocation
contract. Median process-attributed CPU time falls from 379.971 to 2.141 ms;
peak process RSS changes from approximately 18.16 to 18.25 MiB, including
the intervening disjoint mutation. The 100k cold control and 128-row second census show higher
medians. The durable retirement ledger and adaptive background work remain
open.

## COW intent, exact-hit group commit and incremental column groups, 22 December 2026 {#performance_group_cow}

The native candidate manifest is
`da3cdf1ccfbd8d971d18f527feebce987d036712011324c390633d81e0cb7633`.
The paired baseline is the local verified checkpoint
`09592a75dd59c50775326f46dcb464c738d22ab7`. Its source manifest is
`0d889121fa35f063f6f29d9bc1eb5d95a3bfa008d57b98ac7636f09ff819c710`.
The ordinary system campaign independently accepts 355 observations across
25 profiles and replays all 3,386 statistics. Both arms use Apple M4 with
16 GiB RAM and macOS 27.3.1 (26C91). The
[measurement and verification record](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/README.md)
and @ref performance_results "complete results" retain the environment,
oracles and matched ratios. Optional modes and incremental staging have
separate dedicated profiles. The system campaign uses ordinary settings.

| Indicator | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Eight readers (op/s) | 464,092 → 444,915 | 373,073 → 365,761 | 357,139 |
| Eight mixed clients, writer (op/s) | 90.51 → 86.14 | 85.66 → 94.54 | 323.37 |
| 100k analytical grouped JOIN P50 (ms) | 20.60 → 21.61 | 23.28 → 23.39 | 23.70 |
| 100k analytical three-table JOIN P50 (µs) | 77.71 → 90.50 | 115.96 → 118.21 | 48.88 |
| 100k analytical nonindexed order P50 (ms) | 22.82 → 23.22 | 25.54 → 25.36 | 33.78 |
| 1M × 30 SQL load (rows/s) | 348,786 → 350,160 | 347,538 → 347,821 | 311,431 |
| 1M × 30 commit + checkpoint (ms) | 597.83 → 587.39 | 580.48 → 582.16 | 108.59 |
| 1M × 30 main file (MiB) | 129.80 → 129.80 | 240.47 → 240.47 | 89.72 |
| 1M × 30 peak RSS (MiB) | 15.08 → 15.23 | 15.63 → 15.59 | 11.88 |
| 1M × 30 reopen (ms) | 0.349 → 0.363 | 0.328 → 0.344 | 1.040 |
| 1M × 30 warm point P50 (µs) | 2.583 → 2.333 | 2.750 → 2.208 | 22.500 |

The system campaign preserves advantages in multi-reader throughput,
nonindexed sorting, million-row SQL load and warm point lookup. Grouped JOIN
at 100k shows higher medians with both layouts still ahead of the reference.
Three-relation JOIN and mixed writer service remain significant gaps. The
first filtered SUM at 1M is 82.37 and 75.93 ms against 58.87 ms. The
single-pair 1 GiB delta load changes from 4.408 to 5.661 s, while its scan
changes from 481.64 to 427.00 ms against 426.61 ms. These individual
observations do not establish repeated latency distributions. The measured
system changes include all integrated refinements, with separate physical
strategy controls below.

### Metadata-only COW and group publication

The optional [COW intent](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0087-v3-cow-intent.md)
retains a bounded 160-byte provisional marker, the exact old and new root
bindings, complete virtual ordered-frame checksum and original logical
quota. One WAL, one main and one WAL retirement synchronization acknowledge
an admitted fresh-tail commit. The native fault-engine witness independently
checks the exact reopened content and requested I/O sequence.

| Fresh SQL rows × columns | Ordinary WAL bytes | COW WAL bytes | Main requested bytes, both | Sync order |
| --- | ---: | ---: | ---: | --- |
| 128 × 3 | 11,242 | 160 | 131,072 | WMW |
| 100k × 30 | 17,048,072 | 160 | 17,039,360 | WMW |
| 1M × 30 | 187,231,848 | 160 | 186,974,208 | WMW |

These six observations count software transfer requests. The separately
measured durations and attributed process traffic retain their own boundaries.
The [bounded group commit](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0089-v3-bounded-group-commit.md)
can combine up to eight overlapping exact-hit same-table writers, with
no more than 64 disjoint immutable-key replacements, into one physical
generation. Queue capacity and the collection interval are bounded, and
independent ordinary commit handles incompatibility or definite capacity
rejection. A deterministic native fixture publishes eight stale disjoint
writers in one generation after a ninth independent writer, with three
synchronization requests and an intact pinned snapshot. Combining this
mode with COW retains the 160-byte marker. Recovery, reached I/O errors,
conflict, rollback and allocation outcomes are checked before adoption.

### Dedicated writer and bulk controls

Five matched observations per arm exercise one, two, four and eight
participants at 10k and 100k seed rows, with 64 exact disjoint point
updates. Native participants prepare on the same captured generation for
each wave, then submit concurrently. The reference serializes its own
writer admission with the wait included in the preparation and submission
intervals. Checkpoint is included in complete throughput. The separately
measured commit interval starts when the caller invokes commit. Each arm
verifies every resulting row before closing and after reopening.

| Eight clients | V3 prior | V3 ordinary | COW | Group | Group + COW | External reference |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10k throughput (op/s) | 69.99 | 72.22 | 70.61 | 336.56 | 336.08 | 237.74 |
| 10k submission P50 (ms) | 54.687 | 53.079 | 54.665 | 12.663 | 12.663 | 19.755 |
| 10k complete time (ms) | 914.450 | 886.240 | 906.369 | 190.160 | 190.432 | 269.205 |
| 10k physical generations | 64 | 64 | 64 | 8 | 8 | — |
| 10k attributed writes (MB) | 9.699 | 9.699 | 8.651 | 2.949 | 1.950 | 1.061 |
| 10k peak RSS (MiB) | 11.08 | 11.17 | 11.17 | 10.61 | 10.58 | 7.70 |
| 100k throughput (op/s) | 40.09 | 39.92 | 39.60 | 69.75 | 69.50 | 245.79 |
| 100k submission P50 (ms) | 56.057 | 50.013 | 51.086 | 11.635 | 11.749 | 17.881 |
| 100k complete time (ms) | 1,596.599 | 1,603.012 | 1,616.221 | 917.541 | 920.879 | 260.381 |
| 100k physical generations | 64 | 64 | 64 | 8 | 8 | — |
| 100k attributed writes (MB) | 9.961 | 9.961 | 8.651 | 3.080 | 1.999 | 1.905 |
| 100k peak RSS (MiB) | 15.12 | 15.20 | 15.20 | 14.63 | 14.66 | 9.45 |

The 10k group+COW eight-client median paired throughput ratio against the
ordinary candidate is 4.683×. At 100k the ratio is 1.742×, while attributed
writes fall to 0.201×. The complete 100k service remains below reference.
The first wave of cold private preparation reaches approximately 818 ms P95
across the native profiles; the median subsequent preparation is much shorter.
The checked catalog checkpoint measures rows and index proofs under the shared
checkpoint cache admission when an exact prior extent is not available. This
cold boundary limits overall throughput even though the eight-client median
submission interval improves beyond the external reference in this control.
Persistent, incrementally maintained checked catalog extent and index closure
witnesses are a priority. Their refinement must retain cold-open and reached
error contracts. The singleton controls retain one generation per request and
show the cost of the coalescing interval.

The bulk workload has its own data values and phase boundaries, independent
of the standard scale campaign. Five pairs are repeated for each of the
three scale profiles, with the prior ordinary, current ordinary, metadata
COW, separate sealed intent and reference arm.

| 1M × 30 | V3 prior | V3 ordinary | Metadata COW | Sealed intent | External reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| Commit and checkpoint (ms) | 684.163 | 656.149 | 577.346 | 576.714 | 152.791 |
| Total durable load (s) | 3.500 | 3.527 | 3.429 | 3.424 | 3.463 |
| Attributed commit writes (MB) | 573.739 | 573.739 | 386.507 | 386.523 | 129.466 |
| Main file (MiB) | 178.406 | 178.406 | 178.406 | 178.406 | 121.367 |
| Peak RSS (MiB) | 13.89 | 13.91 | 13.92 | 13.89 | 9.72 |

The COW paired durable interval falls to 0.8785 of the ordinary candidate;
its attributed writes fall to 0.6737 with equal file extent. The separately
sealed mode retains two additional sync requests, with a similar wall-time
median at this scale. Both optional modes retain complete reopened data
and exact fault/recovery responsibility. Requested WAL bytes recorded by the
fault-engine witness above have a different boundary from process I/O.

### Incremental column groups and exact reused references

The 60 independently validated observations cover 10k, 100k and 1M
rows with eight nonnullable BIGINT columns, one or four updated previously
placed groups, and 32 newly appended rows in the bounded sparse transaction
profile. Each paired arm starts with an actual physical consolidated segment
and verifies the exact row-record overlays and the appended suffix before
measurement. The measured interval is the second durable consolidation.
After reopen every cell, row identity, logical revision, primary index and
retained group coordinate is checked. The probe observes actual logical
main-file growth and process-attributed writes. Setup, retained residency
and the final peak RSS are available in the complete report.

| Rows × columns | Updated groups | Consolidation prior → candidate (ms) | Added main pages prior → candidate | Attributed writes prior → candidate (MiB) |
| --- | ---: | ---: | ---: | ---: |
| 10k × 8 | 1 | 14.642 → 14.450 | 50 → 15 | 2.301 → 0.555 |
| 10k × 8 | 4 | 15.593 → 13.622 | 50 → 30 | 2.301 → 1.336 |
| 100k × 8 | 1 | 38.202 → 19.508 | 432 → 15 | 26.426 → 0.605 |
| 100k × 8 | 4 | 39.964 → 21.888 | 432 → 30 | 26.426 → 1.387 |
| 1M × 8 | 1 | 304.425 → 111.902 | 4,280 → 18 | 268.574 → 0.559 |
| 1M × 8 | 4 | 299.862 → 112.658 | 4,280 → 33 | 268.574 → 1.594 |

At 1M rows with one updated group, the candidate retains all 557 unaffected
groups and all one million record versions, with matched median consolidation
ratio 0.3710. The four-updated-group profile retains all 554 unaffected
groups and all versions, with ratio 0.3753. Peak RSS stays near 17.4 MiB.
Clean group validation still checks the reached tiles and exact immutable
owners; only dirty groups and the associated locator paths require new
physical images. The general shape retains its complete checked route.
The current sparse exact-hit SQL update path requires fully placed rows
before the update, followed by the bounded append in this fixture. General
mixed-prefix updates, variable-width and approximate typed segments,
background consolidation and persistent retirement remain refinement work.

### Shared JOIN scratch and compact relational ordering

The 200 matched compound JOIN observations cover eight profiles with exact
ordered six-cell pair oracles, verified physical source placement and separate
first-error checks. The measured candidate admits complete right-key and
permutation arrays from the existing 1 MiB statement and 4 MiB database
resident credit, independently for each array. Otherwise the existing checked
paged arrays preserve the same comparison carrier and SQL debit. Completed
relational inputs can also reuse the existing 4 MiB bounded compact result
ordering allowance for direct non-null BIGINT projections. Both refinements
retain the ordinary emitter, NULL behavior, encounter order, comparison
schedule, first-error precedence and fallback. The credit does not imply a
global RSS bound across all execution domains.

| Profile, warm median | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| USING 16 × 8 (µs) | 17.42 → 14.75 | 14.67 → 16.58 | 24.46 |
| USING 4,096 × 64 (ms) | 2.807 → 2.796 | 2.897 → 2.897 | 3.172 |
| NATURAL 4,096 × 64 (ms) | 2.777 → 2.772 | 2.907 → 2.886 | 3.178 |
| USING 20k × 20k (ms) | 337.455 → 29.400 | 337.702 → 30.542 | 28.334 |
| NATURAL 20k × 20k (ms) | 95.581 → 16.937 | 96.458 → 18.132 | 20.886 |
| ON 16 × 8 ordinary fallback (µs) | 59.46 → 55.71 | 50.67 → 50.83 | 24.54 |
| ON selective 1,024 × 1,024 (ms) | 0.733 → 0.731 | 0.817 → 0.829 | 0.955 |
| ON skew 512 × 256 (ms) | 3.192 → 3.195 | 3.235 → 3.275 | 5.217 |

At 20k × 20k, USING emits 37,646 matching pairs. Its paired median
speedups are 11.459× and 11.067×, bringing both layouts close to the
reference. NATURAL emits 18,823 pairs with paired speedups of 5.628× and
5.301×, ahead of the reference on this workload. USING peak RSS falls from
24.141 to 23.375 MiB and from 28.109 to 27.266 MiB against 21.094 MiB.
NATURAL peak RSS falls from 20.328 to 18.516 MiB and from 24.375 to
22.797 MiB against 13.766 MiB. Short and inline controls remain mixed;
ordinary ON fallback retains its reference latency gap.

The separate ordinary 100k analytical profile records grouped JOIN P50 of
21.607 and 23.387 ms after 20.603 and 23.280 ms, against 23.696 ms. Its
three-table JOIN reaches 90.50 and 118.21 µs against 48.88 µs. Those
profiles measure the integrated revision and retain their prior physical
shapes. Their differences do not isolate one kernel's contribution. General
physical cost selection, persistent composite/secondary indexes, algebraic
logical-work accounting, and shared admission for other sort and spill
owners remain open.


## Durable publication, row versions and typed relational execution, 22 December 2026 {#performance_durable_prefix}

The native candidate manifest is
`cad0479de3be8c8f68fb798027a8ddf314024215370670ebfb8c35d2357d5cec`.
The paired baseline is public revision `b8a1b470f6a4288131d9521fc84cdfb6b6864d5b`.
The ordinary system campaign independently accepts 355 observations across
25 profiles and replays all 3,386 statistics. Both source revisions use the
same Apple M4 with 16 GiB RAM and macOS 27.3.1 (26C91). The
[measurement and verification record](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/README.md)
and [complete paired results of that iteration](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/results.md) retain the measured bounds,
raw observations and matched ratios. Optional durability modes have separate
measurements. The system campaign uses ordinary durability settings.

| Indicator | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Eight readers (op/s) | 447,536 → 462,050 | 370,623 → 371,230 | 351,281 |
| Mixed eight clients, writer (op/s) | 87.31 → 88.26 | 85.87 → 85.05 | 246.10 |
| Eight readers, peak RSS (MiB) | 11.03 → 11.03 | 13.08 → 12.41 | 8.25 |
| 100k analytical grouped JOIN P50 (ms) | 24.36 → 20.22 | 26.41 → 22.44 | 23.49 |
| 100k analytical nonindexed order P50 (ms) | 22.88 → 23.35 | 24.86 → 25.20 | 33.52 |
| 100k analytical scan P50 (ms) | 10.50 → 10.52 | 12.03 → 12.97 | 10.63 |
| 1M × 30 SQL load (rows/s) | 348,099 → 348,206 | 348,064 → 351,519 | 311,477 |
| 1M × 30 commit + checkpoint (ms) | 543.38 → 572.14 | 573.00 → 556.25 | 113.25 |
| 1M × 30 main file (MiB) | 129.80 → 129.80 | 259.73 → 240.47 | 89.72 |
| 1M × 30 peak RSS (MiB) | 15.03 → 15.06 | 15.64 → 15.58 | 11.97 |
| 1M × 30 reopen (ms) | 0.367 → 0.377 | 0.389 → 0.392 | 1.075 |
| 1M × 30 warm point P50 (µs) | 2.209 → 2.792 | 2.292 → 2.708 | 20.833 |

Grouped JOIN improves in both representations and now leads this particular
reference workload. Warm point lookup incurs a measurable regression while
remaining faster than the reference. The consolidated analytical peak-RSS
median increases from 28.88 to 37.42 MiB. Default durable writer service,
first SUM, main-file extent and single- and three-relation query costs still
have material gaps. The single 1 GiB partitioned delta observation records
344.94 ms for the scan after 404.83 ms and 421.25 ms for the reference.
The consolidated scan takes 408.53 ms after 406.82 ms. These observations
have one pair each.

The [retained redo prefix](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0081-v3-retained-redo-prefix.md)
and [sealed tail intent](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0084-v3-tail-intent.md)
are explicit `DatabaseOptions` choices. The first amortizes retirement of
up to eight installed records within a 1 MiB cap. The second admits large
fresh tails with a verified complete seal. The native fault-engine witness
for 1M × 30 transfers 187,231,848 WAL bytes through ordinary redo and 208
through the intent mode, with identical requested main and private bytes.
Ordinary publication requests `WMW`, and the intent requests `WMWMW`. This
witness counts actual software I/O requests, independently from wall time
and attributed process traffic. Both modes retain the ordinary fallback.

### Dedicated durable and same-root controls

Five independent matched observations per arm compare the newly admitted
modes, ordinary candidate execution, exact preceding execution, and the
external reference where the operation contracts match. End-to-end totals
include final checkpoint. The bulk control exercises a distinct SQL input
and extent from the standard scale campaign.

| Workload and boundary | V3 prior | V3 ordinary | V3 optional mode | External reference |
| --- | ---: | ---: | ---: | ---: |
| 128 rows, point acknowledgement P50 (ms) | 10.965 | 10.928 | 6.977 | 3.947 |
| 10k rows, point acknowledgement P50 (ms) | 11.691 | 10.949 | 7.846 | 3.964 |
| 100k rows, point acknowledgement P50 (ms) | 11.800 | 11.752 | 7.693 | 3.946 |
| 100k rows, point throughput with checkpoint (op/s) | 84.67 | 85.46 | 124.01 | 254.48 |
| 100k rows, point peak RSS (MiB) | 14.39 | 14.45 | 14.48 | 9.28 |
| 1M × 30 fresh-tail commit + checkpoint (ms) | 656.00 | 659.39 | 573.36 | 152.79 |
| 1M × 30 fresh-tail complete load (s) | 3.510 | 3.450 | 3.374 | 3.422 |
| 1M × 30 fresh-tail attributed commit writes (MiB) | 547.16 | 547.16 | 368.62 | 123.47 |
| 1M × 30 fresh-tail peak RSS (MiB) | 13.91 | 13.91 | 13.89 | 9.67 |

The 100k retained point throughput paired ratio against ordinary execution
is 1.462. Attributed writes increase 5.26% and the final main extent stays
identical. Tail intent lowers the paired median durable interval by 13.05%
and attributed commit writes by 32.63% versus ordinary candidate execution.
The 128-row and 100k-row bulk profiles exercise the ordinary fallback.
For same-root prepared writers, four disjoint UPDATE transactions share
each starting snapshot. The final effects and 64 total operations are
identical across both source revisions. Conflicts fall from 48 to zero
at both 10k and 100k rows, with first-attempt successes rising from 16 to 64.
At 100k rows total duration changes from 1.573 to 1.569 s. Commit remains
serialized and the reference comparison of ordinary mixed clients remains
separate.

### Mixed exact-coordinate column segments

The independent typed workload uses ten nullable coordinate types, with
all cells and exact DECIMAL scales checked after reopen. Prior consolidated
storage retains row-backed placement, while the candidate verifies a native
column segment. Neither arm changes SQL values. The workload covers 1k,
10k and 100k rows and its type declarations have a separate exact oracle.

| At 100k × 10 | Prior delta | Prior consolidated | Candidate delta | Candidate consolidated |
| --- | ---: | ---: | ---: | ---: |
| COUNT first call (ms) | 47.442 | 47.401 | 48.871 | 45.077 |
| COUNT warm median (ms) | 46.819 | 47.944 | 47.855 | 44.386 |
| Range warm median (ms) | 34.282 | 34.506 | 36.134 | 33.595 |
| Point warm median (µs) | 35.396 | 35.251 | 39.563 | 95.438 |
| Consolidation (ms) | 0 | 12.145 | 0 | 178.375 |
| Final main file (MiB) | 13.484 | 13.531 | 13.484 | 21.984 |
| Peak RSS (MiB) | 13.859 | 13.922 | 14.016 | 14.531 |

The consolidated COUNT warm paired ratio reaches 0.939 and the range
ratio is 0.975. Warm lookup incurs a 2.758× paired increase. Physical
consolidation has a higher cost than the previous metadata-only placement
operation. The new admitted mode makes more SQL types physically columnar,
with measurable storage, construction and random-access costs. Segment
statistics, more compact typed encodings and adaptive incremental
consolidation remain open.

### Compound relational JOIN strategies

The 200 compound-key observations cover eight profiles with exact ordered
six-cell result oracles, actual source placement witnesses and separate
first-error checks. In the admitted total non-null equality conjunction,
lexicographic tuple sorting and bounded binary search replace the nested
pair comparisons while accounting for the complete ordinary logical work.
The ordinary comparator remains available for inadmissible inputs. The
USING/NATURAL profiles also exercise a shared bounded tuple cache and
native paged intermediate storage.

| Profile, warm median | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| USING 16 × 8 (µs) | 18.83 → 16.92 | 17.04 → 16.42 | 25.08 |
| USING 4,096 × 64 (ms) | 4.093 → 2.794 | 4.135 → 2.900 | 3.178 |
| NATURAL 4,096 × 64 (ms) | 4.085 → 2.809 | 4.140 → 2.892 | 3.135 |
| USING 20k × 20k (ms) | 1,622.970 → 334.508 | 1,627.863 → 336.228 | 28.610 |
| NATURAL 20k × 20k (ms) | 294.632 → 94.924 | 295.343 → 96.653 | 20.739 |
| ON 16 × 8 ordinary fallback (µs) | 52.96 → 50.67 | 45.96 → 50.42 | 25.00 |
| ON selective 1,024 × 1,024 (ms) | 316.732 → 0.629 | 315.106 → 0.709 | 0.960 |
| ON skew 512 × 256 (ms) | 35.167 → 3.227 | 35.364 → 3.234 | 5.238 |

For the selective profile the paired median speedups are 505.429× and
444.705×, with 963 result pairs. Both admitted ON profiles lead the reference.
The paged USING/NATURAL queries still have substantial reference gaps despite
reducing latency and peak RSS. For paged USING, peak RSS declines from
26.828 to 24.406 MiB and from 30.922 to 28.453 MiB, against 21.156 MiB.
The small ON fallback paired ratios show 1.5% and 2.9% higher latency.
The 4 MiB resident-row budget applies to its modeled relation-row owners.
Other operator memory domains and complete cost selection remain open.

### Bounded structural CRUD and stable placement revisions

The standard paired campaign repeats the same three-column BIGINT CRUD workload at 1,000, 10,000 and 100,000 seed rows, with 100, 20 and 3 cycles respectively. Each cycle includes the same single-row and 32-row INSERT, UPDATE and DELETE operations, independent result checks and the exact durable commit boundary (including the explicit checkpoint of the reference engine). Delta and consolidated identify the initial placement. A logical erasure can demote the consolidated prefix during the workload. The latency figures below are medians across the three accepted process runs of each arm. The dedicated optional redo and tail-intent protocols are measured separately.

| Seed rows | Initial placement | 32-row INSERT end to end (ms) | 32-row DELETE execute (ms) | 32-row DELETE end to end (ms) | 32-row UPDATE end to end (ms) |
| ---: | --- | ---: | ---: | ---: | ---: |
| 1,000 | Delta | 13.977 → 11.515 | 1.523 → 0.749 | 13.839 → 13.680 | 14.047 → 14.115 |
| 1,000 | Consolidated | 14.040 → 11.307 | 1.559 → 0.797 | 13.864 → 13.599 | 13.733 → 14.083 |
| 1,000 | Reference | 10.902 | 0.021 | 10.898 | 10.911 |
| 10,000 | Delta | 22.070 → 11.353 | 6.905 → 0.702 | 22.840 → 13.389 | 13.617 → 13.473 |
| 10,000 | Consolidated | 22.345 → 11.203 | 7.053 → 0.816 | 22.518 → 13.062 | 13.372 → 14.053 |
| 10,000 | Reference | 11.935 | 0.021 | 11.931 | 11.953 |
| 100,000 | Delta | 104.281 → 12.744 | 61.114 → 0.613 | 112.489 → 13.619 | 13.702 → 13.145 |
| 100,000 | Consolidated | 102.634 → 11.966 | 64.294 → 0.613 | 116.940 → 13.625 | 12.801 → 13.395 |
| 100,000 | Reference | 11.960 | 0.008 | 11.970 | 11.987 |

At 100,000 rows, the mixed sparse writer reduces batch INSERT commit time from 104.049 to 12.510 ms in delta and from 102.402 to 11.749 ms in the initially consolidated arm. Batch DELETE execution drops from 61.114 to 0.613 ms and from 64.294 to 0.613 ms. The median matched candidate/prior ratios for end-to-end INSERT are 0.121 and 0.116, and for end-to-end DELETE are 0.121 and 0.114. The reference executes the same 32-row DELETE in 0.008 ms at 100,000 rows. Small operations remain dominated by durable synchronization. The 1,000-row consolidated batch UPDATE execution changes from 0.904 to 1.178 ms, and the 100,000-row delta single DELETE end-to-end changes from 10.910 to 11.878 ms. Batched UPDATE at 100,000 rows remains near its prior latency and above the reference in both placements.

| Seed rows | Initial placement | Final main-file length (MiB) | Process-attributed writes (MiB) | Peak process RSS (MiB) |
| ---: | --- | ---: | ---: | ---: |
| 1,000 | Delta | 80.000 → 66.125 | 127.984 → 94.590 | 9.828 → 9.938 |
| 1,000 | Consolidated | 80.344 → 66.422 | 128.168 → 94.754 | 10.109 → 10.234 |
| 1,000 | Reference | 0.020 | 11.734 | 7.141 |
| 10,000 | Delta | 44.109 → 14.141 | 103.062 → 19.020 | 12.234 → 11.844 |
| 10,000 | Consolidated | 46.047 → 15.859 | 105.176 → 21.117 | 12.422 → 12.266 |
| 10,000 | Reference | 0.133 | 3.465 | 8.672 |
| 100,000 | Delta | 55.094 → 9.766 | 167.719 → 3.066 | 25.719 → 25.812 |
| 100,000 | Consolidated | 73.094 → 25.828 | 195.180 → 30.516 | 25.922 → 25.938 |
| 100,000 | Reference | 1.195 | 0.477 | 23.625 |

The writer copies the union of touched directory and primary-index paths for at most 64 admitted net edits in one table with a unary BIGINT primary key and at most 32 non-null BIGINT columns. The private overlay retains at most 256 keys, row identities never recycle, and the ordinary checked replacement remains available for inadmissible structural shapes. This path reduces the growth of repeated admitted mutations. General replacement continues to cover other physical shapes. Main-file length is the final durable logical extent. The 16 KiB V3 page size remains fixed. At one million rows and 30 columns, the delta main extent remains 129.797 MiB and the consolidated extent decreases from 259.734 to 240.469 MiB, against 89.723 MiB for the reference. The latter is a separate scale workload and still leaves a substantial extent gap.

The descriptor now distinguishes a physical revision from a logical data revision. Equal revisions use the existing descriptor encoding. A checked pure consolidation may retain the prior data revision and add one eight-byte field within the existing page. An observed-only table can therefore change physical layout without forcing a disjoint writer to conflict. The narrowly admitted stale exact-hit UPDATE validates at most 64 original and latest rows, including RowId, version, membership and layout proofs. An all-miss logical DML still advances both revisions. General predicate/absence validation and general stale-write rebasing remain open. Native revision and recovery tests establish these transition properties. Separating their individual performance contribution requires dedicated measurements.

## Bound execution, sparse write sets and contiguous TEXT overflow, 22 December 2026 {#performance_architectural_refinements}

The native paired iteration starts from manifest
`7e996cf1d037825ef6c1045fb31673bd5136d343c6686d86b61848047cee7e53`
at exact baseline revision `6067da5dc5d98fa567c17321aae67f415b98cbb9`.
The candidate manifest SHA-256 is
`16a3ad757d4fa6e44a8495631c8d363f628a4f9fdf2c2cc4ef389b0fa3e1930c`.
All **355 independent native Release observations across 25 profiles** passed
exact oracles. The offline validator recalculated 3,386 statistics. Both
arms use Apple M4 with 16 GiB RAM and macOS 27.3.1 (26C91). The
[historical campaign](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/README.md)
and [complete paired system report](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/results.md) contain the
observations, matched ratios, spread, telemetry and reproduction commands.

The [bounded transaction write set](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-sparse-transaction-write-set.md)
retains up to 256 net key edits per table against the exact registered
immutable epoch, for admitted unary BIGINT primary keys and fixed
non-null BIGINT rows of at most 32 columns. It uses checked key probes,
stable RowIds and the ordinary bound expressions. Point UPDATE can
settle fixed-width logical work despite RowId gaps. An admitted range
of up to 64 keys proves that the complete predicate and assignment work
fits, then evaluates the selected rows in their original encounter order.
For up to 64 unchanged-key replacements, the physical writer rewrites
the union of touched directory paths once, preserving the primary index,
untouched coordinates, row placement and snapshot ownership. Multipoint
insertion and erasure retain the complete paged replacement fallback.
The range preparation applies to the explicit private transaction path.

[Execution-private bound scalar roots](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/borrowed-select-input.md#execution-private-bound-scalar-roots)
resolve direct column ordinals and types during the ordinary binder. The
optional lowered expression owner admits at most 4,096 occurrences and a
bounded copied syntax extent. Its generic residual evaluator uses those
checked ordinals while retaining original syntax for the established typed
operator selection. The
[fused native row filter and projection](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-ordered-and-aggregate-select.md#fused-native-row-filter-and-direct-projection)
borrows fully checked BIGINT streams and only materializes admitted selected
lanes after OFFSET and work checks. The
[resident signed join run lookup](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/relational-joins.md#resident-signed-run-lookup)
retains up to 4,096 direct slots within a checked key span. It replays the
actual qualified lower-bound debit and original per-pair checks. Right
ordinal sorting remains charged, with `O(R log(R+1)+L+M)` physical key and
match work for admitted dense spans and the ordinary route for other domains.

The [contiguous TEXT overflow mode](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0079-v3-contiguous-text-overflow.md)
admits a checked run of adjacent immutable chunks with an explicit row-value
format tag and exact owner, extent and per-page verification. It avoids
separate overflow lookup pages in the admitted layout. The existing indexed
representation accepts other shapes. Independent private preparations now
share the bounded [reader-lane admission](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-concurrent-private-preparation.md)
while final destination selection and publication remain serialized.

Tables show arm medians and the matched median candidate/prior (C/P) and
reference/candidate (R/C) ratios in the original metric direction. A lower
latency or storage value and a higher throughput value are favorable. The
median of matched ratios can differ from a ratio of the two arm medians.
The CRUD execute measurements cover private statement preparation; the
complete mutation includes durable commit and checkpoint.

### Durable mutations, 1,000 rows and 100 attempts

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Single UPDATE total P50 (ms) | 12.710 → 11.439 | 12.686 → 11.480 | 11.046 | 0.885× / 0.901× | 0.986× / 0.981× |
| Single UPDATE execute P50 (ms) | 1.346 → 0.068 | 1.284 → 0.066 | 0.016 | 0.050× / 0.052× | 0.255× / 0.249× |
| Single UPDATE commit/checkpoint P50 (ms) | 11.382 → 11.372 | 10.995 → 11.407 | 11.024 | 0.995× / 1.010× | 0.994× / 0.989× |
| Single INSERT total P50 (ms) | 12.726 → 11.600 | 12.861 → 10.812 | 10.947 | 0.897× / 0.840× | 0.944× / 1.017× |
| Single DELETE total P50 (ms) | 12.836 → 11.874 | 12.911 → 11.738 | 10.935 | 0.866× / 0.905× | 0.921× / 0.932× |
| Batch UPDATE total P50 (ms) | 13.661 → 14.439 | 13.737 → 14.582 | 10.984 | 1.057× / 1.061× | 0.765× / 0.753× |
| Batch UPDATE execute P50 (ms) | 1.539 → 0.899 | 1.547 → 1.521 | 0.032 | 0.588× / 0.913× | 0.036× / 0.021× |
| Batch UPDATE commit/checkpoint P50 (ms) | 12.063 → 12.972 | 12.214 → 13.644 | 10.941 | 1.097× / 1.121× | 0.844× / 0.805× |
| Batch INSERT total P50 (ms) | 13.864 → 14.092 | 12.991 → 14.893 | 10.958 | 1.074× / 1.146× | 0.778× / 0.784× |
| Batch DELETE total P50 (ms) | 13.829 → 13.770 | 13.793 → 13.745 | 10.901 | 0.996× / 0.999× | 0.792× / 0.793× |
| Attributed process writes (MiB) | 156.078 → 127.984 | 156.469 → 128.168 | 11.734 | 0.820× / 0.819× | 0.092× / 0.092× |
| Process peak RSS (MiB) | 9.562 → 9.875 | 10.000 → 10.078 | 7.125 | 1.034× / 1.006× | 0.722× / 0.707× |
| Single UPDATE total P99 (ms) | 15.017 → 13.123 | 14.697 → 14.777 | 15.000 | 0.874× / 1.024× | 1.143× / 1.015× |
| Single INSERT total P99 (ms) | 14.737 → 12.762 | 15.547 → 12.839 | 15.883 | 0.854× / 0.865× | 1.245× / 1.166× |
| Single DELETE total P99 (ms) | 14.840 → 13.010 | 15.821 → 13.712 | 16.255 | 0.877× / 0.865× | 1.249× / 1.178× |

At 1,000 rows the median single UPDATE execute phase drops from 1.346 and
1.284 ms to 68 and 66 µs. Its total durable operation reaches 11.439 and
11.480 ms versus 11.046 ms for reference. Single INSERT and DELETE totals
also improve, and all six single-mutation P99 arm medians are below the
reference. Attributed writes decline by matched ratios 0.820 and 0.819.
Batch UPDATE total increases by 5.7% and 6.1% between matched ratios,
while batch INSERT also regresses. The faster preparation phase has a
smaller end-to-end effect when durable commit dominates.

### Durable mutations, 10,000 rows and 20 attempts

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Single UPDATE total P50 (ms) | 16.612 → 11.110 | 16.604 → 10.320 | 11.947 | 0.669× / 0.629× | 1.075× / 1.106× |
| Single UPDATE execute P50 (ms) | 5.011 → 0.046 | 4.948 → 0.046 | 0.021 | 0.009× / 0.009× | 0.450× / 0.458× |
| Single UPDATE commit/checkpoint P50 (ms) | 11.688 → 11.065 | 11.610 → 10.274 | 11.924 | 0.947× / 0.889× | 1.078× / 1.109× |
| Single INSERT total P50 (ms) | 15.414 → 11.363 | 15.888 → 11.405 | 11.964 | 0.735× / 0.717× | 1.050× / 1.049× |
| Single DELETE total P50 (ms) | 16.837 → 10.966 | 16.881 → 11.046 | 11.959 | 0.651× / 0.654× | 1.087× / 1.083× |
| Batch UPDATE total P50 (ms) | 22.484 → 13.337 | 22.063 → 12.791 | 11.976 | 0.607× / 0.582× | 0.847× / 0.893× |
| Batch UPDATE execute P50 (ms) | 6.740 → 0.700 | 6.714 → 0.696 | 0.034 | 0.104× / 0.104× | 0.048× / 0.051× |
| Batch UPDATE commit/checkpoint P50 (ms) | 15.681 → 12.635 | 15.218 → 12.110 | 11.942 | 0.829× / 0.799× | 0.891× / 0.936× |
| Batch INSERT total P50 (ms) | 19.861 → 22.128 | 19.489 → 22.435 | 11.940 | 1.114× / 1.130× | 0.540× / 0.530× |
| Batch DELETE total P50 (ms) | 22.423 → 22.463 | 22.346 → 22.408 | 11.950 | 1.002× / 1.001× | 0.512× / 0.533× |
| Attributed process writes (MiB) | 173.621 → 103.062 | 177.535 → 105.164 | 3.465 | 0.594× / 0.592× | 0.034× / 0.033× |
| Process peak RSS (MiB) | 11.375 → 12.203 | 13.312 → 13.016 | 8.641 | 1.073× / 0.975× | 0.707× / 0.664× |

At 10,000 rows all three single-mutation total medians are below reference
in both layouts. The batch UPDATE executes in about 0.7 ms and total time
falls to 13.337 and 12.791 ms, still above the reference's 11.976 ms.
Batch INSERT and DELETE remain slower, and attributed writes are around
30 times reference despite the approximately 41% matched reduction.

### Durable mutations, 100,000 rows and 3 attempts

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Single UPDATE total P50 (ms) | 56.127 → 11.665 | 55.188 → 12.258 | 11.931 | 0.208× / 0.222× | 1.018× / 0.969× |
| Single UPDATE execute P50 (ms) | 43.673 → 0.077 | 44.176 → 0.082 | 0.008 | 0.002× / 0.002× | 0.101× / 0.091× |
| Single UPDATE commit/checkpoint P50 (ms) | 12.237 → 11.603 | 11.988 → 12.185 | 11.924 | 0.948× / 1.013× | 1.023× / 0.974× |
| Single INSERT total P50 (ms) | 44.960 → 11.599 | 45.472 → 11.327 | 12.002 | 0.260× / 0.251× | 1.031× / 1.068× |
| Single DELETE total P50 (ms) | 57.026 → 10.938 | 55.682 → 10.912 | 11.965 | 0.192× / 0.196× | 1.094× / 1.089× |
| Batch UPDATE total P50 (ms) | 108.772 → 14.127 | 109.882 → 13.357 | 11.953 | 0.126× / 0.116× | 0.843× / 0.892× |
| Batch UPDATE execute P50 (ms) | 60.321 → 0.624 | 61.442 → 0.630 | 0.034 | 0.010× / 0.010× | 0.055× / 0.055× |
| Batch UPDATE commit/checkpoint P50 (ms) | 49.111 → 13.465 | 49.574 → 12.727 | 11.903 | 0.267× / 0.252× | 0.882× / 0.933× |
| Batch INSERT total P50 (ms) | 82.897 → 101.088 | 83.031 → 100.034 | 11.919 | 1.218× / 1.191× | 0.109× / 0.110× |
| Batch DELETE total P50 (ms) | 111.105 → 112.762 | 111.240 → 114.802 | 12.002 | 1.019× / 1.032× | 0.106× / 0.105× |
| Attributed process writes (MiB) | 291.883 → 167.719 | 344.914 → 195.180 | 0.477 | 0.575× / 0.566× | 0.003× / 0.002× |
| Process peak RSS (MiB) | 25.531 → 25.672 | 25.812 → 25.859 | 23.594 | 1.006× / 1.004× | 0.919× / 0.912× |

The largest measured CRUD gain is at 100,000 rows. Private single UPDATE
falls from 43.673 and 44.176 ms to 76.875 and 81.625 µs. Single INSERT
falls from 32.714 and 32.907 ms to 47.375 and 40.875 µs. Single DELETE
falls from 43.798 and 44.019 ms to 27.541 and 27.916 µs. The total single
mutations reach roughly 11–12 ms, close to reference. Batch UPDATE execute
falls from 60.321 and 61.442 ms to 623.750 and 629.708 µs, while its total
median falls to 14.127 and 13.357 ms versus 11.953 ms for reference.

The batch INSERT prepare phase also falls from 33.372 and 33.325 ms to
225.958 and 225.708 µs. Its full-replacement commit/checkpoint increases
from 49.642 and 49.523 ms to 100.856 and 99.806 ms, producing a total
regression. Batch DELETE still requires about 113–115 ms total versus
12.002 ms for reference. These operations remain substantial targets for
incremental physical publication. The 100,000-row profile has three
mutation attempts per process; its reported medians and outer observations
do not establish P99 tails.

### Durable scale and reopen, 1,000,000 rows × 30 columns

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| SQL loading (rows/s) | 348,583 → 347,592 | 350,400 → 348,345 | 312,870 | 1.002× / 0.994× | 0.896× / 0.898× |
| Commit and checkpoint (ms) | 589.246 → 594.551 | 584.143 → 596.105 | 113.055 | 1.006× / 1.057× | 0.195× / 0.190× |
| Complete prescribed load (rows/s) | 289,184 → 288,637 | 207,721 → 206,354 | 302,181 | 1.003× / 0.989× | 1.044× / 1.464× |
| Consolidation (ms) | — | 1,403.463 → 1,378.941 | — | — / 0.982× | — / — |
| Main-file logical extent (MiB) | 129.797 → 129.797 | 259.734 → 259.734 | 89.723 | 1.000× / 1.000× | 0.691× / 0.345× |
| Attributed writes per logical byte | 2.941 → 2.941 | 5.883 → 5.883 | 0.881 | 1.000× / 1.000× | 0.300× / 0.150× |
| Process peak RSS (MiB) | 14.750 → 14.984 | 15.375 → 15.547 | 11.891 | 1.013× / 1.012× | 0.794× / 0.760× |
| Reopen (µs) | 366.750 → 362.708 | 379.500 → 383.167 | 978.666 | 0.899× / 0.969× | 2.683× / 2.519× |
| First filtered SUM (ms) | 83.744 → 83.793 | 76.539 → 75.463 | 59.863 | 1.004× / 0.983× | 0.718× / 0.797× |
| First point lookup (µs) | 79.292 → 80.500 | 156.291 → 149.000 | 86.583 | 1.015× / 0.953× | 1.051× / 0.581× |
| Repeated point lookup P50 (µs) | 2.666 → 2.209 | 4.417 → 2.209 | 20.500 | 0.862× / 0.509× | 9.280× / 9.345× |
| Repeated COUNT P50 (µs) | 1.125 → 1.167 | 1.125 → 1.000 | 23,596.042 | 1.037× / 0.889× | 20,219.402× / 23,596.042× |

SQL load throughput remains roughly 11% above reference. The complete
prescribed load is slower in both layouts, and commit/checkpoint remains
about 5.3 times the reference duration. Main extent and attributed bytes
per logical payload byte remain identical to prior. Warm points improve,
particularly the consolidated control, while the first filtered SUM,
first consolidated point and process residency remain above reference.
The warm COUNT operates on a checked published-owner witness and has a
separate first-read boundary.

### Concurrent read-only service, eight clients

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Read-only throughput (op/s) | 446,979 → 447,699 | 361,268 → 360,503 | 356,349 | 1.007× / 0.985× | 0.793× / 1.001× |
| Read-only P50 (µs) | 18.000 → 18.250 | 24.812 → 24.750 | 15.542 | 1.014× / 0.997× | 0.852× / 0.629× |
| Read-only P99 (µs) | 58.250 → 56.583 | 91.958 → 94.292 | 84.750 | 0.971× / 1.007× | 1.571× / 1.000× |
| Process peak RSS (MiB) | 10.875 → 11.047 | 12.984 → 13.125 | 8.250 | 1.017× / 1.008× | 0.748× / 0.629× |

At eight clients the delta arm retains its throughput advantage of around
26% over reference, and the consolidated arm is near parity. Matched
throughput ratios against prior are 1.007 and 0.985. Both P50 arm medians
remain above reference; delta P99 remains lower and consolidated P99 is
higher between the arm medians. Process RSS rises slightly in both
layouts and remains above reference. The profile uses 10,000 rows and
256 attempts per client.

### Concurrent mixed service, seven readers and one writer

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Writer throughput including checkpoint (op/s) | 84.77 → 88.01 | 86.85 → 84.34 | 252.03 | 1.003× / 0.964× | 2.864× / 3.011× |
| Mixed read P50 (µs) | 21.230 → 20.167 | 28.792 → 27.167 | 10.250 | 0.993× / 0.927× | 0.455× / 0.347× |
| Mixed read P99 (µs) | 362.084 → 377.666 | 500.791 → 459.708 | 158.958 | 1.006× / 0.939× | 0.421× / 0.338× |
| Mixed write P95 (ms) | 12.942 → 12.029 | 12.955 → 12.913 | 4.054 | 0.998× / 1.000× | 0.337× / 0.314× |
| Attributed process writes (MiB) | 4.625 → 4.625 | 4.625 → 4.625 | 0.441 | 1.000× / 1.000× | 0.095× / 0.095× |
| Process peak RSS (MiB) | 10.625 → 10.781 | 12.562 → 12.516 | 7.812 | 1.016× / 1.006× | 0.720× / 0.619× |

The mixed profile uses 10,000 rows and 32 attempts per participant.
Attributed writes are unchanged from prior at 4.625 MiB in both layouts,
versus 0.441 MiB for reference. Writer throughput is near the prior
paired ratios and reaches 88.01 and 84.34 op/s, around one third of the
reference rate. Mixed read completion P99 remains above reference and
improves in the consolidated arm. Native acknowledgement includes full
main installation and WAL retirement; the reference rate includes its
final checkpoint. Commit latency and concurrent write service remain
separate optimization boundaries.

### Analytical controls, 10,000 rows

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full materialized scan (ms) | 0.932 → 0.940 | 1.174 → 1.165 | 1.066 | 1.002× / 0.986× | 1.133× / 0.921× |
| Complete nonindexed ordering (ms) | 2.676 → 2.699 | 2.899 → 2.861 | 2.420 | 1.007× / 0.987× | 0.897× / 0.857× |
| Grouped JOIN (ms) | 3.076 → 3.068 | 3.275 → 3.292 | 1.875 | 0.996× / 1.005× | 0.612× / 0.574× |
| Bounded three-relation JOIN (µs) | 59.771 → 57.271 | 85.479 → 80.250 | 20.562 | 0.946× / 0.939× | 0.361× / 0.260× |
| ROW_NUMBER, 128 rows (µs) | 82.209 → 82.812 | 110.000 → 109.729 | 94.938 | 1.003× / 0.989× | 1.143× / 0.879× |
| Process peak RSS (MiB) | 11.281 → 11.453 | 13.062 → 13.297 | 9.344 | 1.021× / 1.018× | 0.810× / 0.703× |

The bounded three-relation JOIN improves by matched duration ratios 0.946
and 0.939, yet remains about 2.8 and 3.9 times the reference arm medians.
Grouped JOIN, ordering and other inspected analytical controls change
little. The broader binder and operator work should be judged against
these measured controls as well as future expressions using its new
admitted shapes.

### Analytical controls, 100,000 rows

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full materialized scan (ms) | 10.386 → 10.312 | 13.003 → 12.891 | 10.734 | 0.993× / 0.989× | 1.028× / 0.822× |
| Complete nonindexed ordering (ms) | 22.831 → 22.973 | 25.288 → 25.029 | 33.914 | 1.006× / 0.985× | 1.474× / 1.353× |
| Grouped JOIN (ms) | 24.646 → 24.548 | 26.587 → 26.462 | 23.520 | 0.996× / 0.995× | 0.962× / 0.889× |
| Bounded three-relation JOIN (µs) | 92.250 → 93.375 | 124.583 → 117.458 | 49.709 | 1.012× / 0.965× | 0.507× / 0.361× |
| ROW_NUMBER, 128 rows (µs) | 97.792 → 91.875 | 119.917 → 119.541 | 125.000 | 0.959× / 1.001× | 1.362× / 1.046× |
| Process peak RSS (MiB) | 36.938 → 37.219 | 37.297 → 37.500 | 26.516 | 1.006× / 1.004× | 0.713× / 0.707× |

At 100,000 rows the full delta scan and both complete ordering and ranking
arm medians are below reference. Grouped JOIN is close to parity.
Three-relation JOIN remains about 1.9 and 2.4 times the reference arm
medians, with only a modest consolidated improvement from prior.
Analytical process RSS remains about 37 MiB compared with 26.516 MiB for
reference, with the current arms close to prior.

### TEXT access, 10,000 rows and twenty attempts

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Consolidation (ms) | — | 12.449 → 12.405 | — | — / 0.996× | — / — |
| Main-file logical extent (MiB) | 4.500 → 4.500 | 6.953 → 6.953 | 1.926 | 1.000× / 1.000× | 0.428× / 0.277× |
| Point hit P50 (µs) | 24.229 → 24.104 | 23.875 → 24.479 | 7.333 | 0.985× / 1.025× | 0.299× / 0.298× |
| Point miss P50 (µs) | 1.667 → 1.645 | 1.542 → 1.583 | 4.500 | 1.013× / 1.041× | 2.735× / 2.867× |
| Ordered range P50 (µs) | 43.562 → 41.084 | 41.312 → 41.229 | 17.520 | 0.950× / 0.997× | 0.417× / 0.425× |
| Nonindexed equality P50 (ms) | 0.957 → 0.936 | 0.948 → 0.935 | 0.514 | 0.978× / 0.983× | 0.547× / 0.550× |
| Nonindexed LIKE P50 (ms) | 1.716 → 1.732 | 1.712 → 1.727 | 0.967 | 1.009× / 1.009× | 0.557× / 0.563× |
| UPDATE commit/checkpoint P50 (ms) | 13.338 → 13.331 | 13.406 → 13.351 | 11.975 | 1.008× / 0.993× | 0.898× / 0.900× |
| Attributed process writes (MiB) | 38.570 → 38.570 | 43.480 → 43.480 | 0.547 | 1.000× / 1.000× | 0.014× / 0.013× |
| Process peak RSS (MiB) | 18.031 → 18.328 | 18.250 → 18.500 | 12.797 | 1.016× / 1.014× | 0.699× / 0.692× |

Primary misses remain around 1.6 µs against 4.5 µs for reference. Primary
hits, ordered range, nonindexed equality and LIKE remain approximately
3.3×, 2.3×, 1.8× and 1.8× the reference duration. These small inline
TEXT shapes retain the checked ordinary overflow controls; their main
file extents are unchanged. Attributed writes and RSS remain above
reference.

### Partitioned payloads, 1,024 MiB

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Load all partitions (s) | 8.482 → 4.377 | 5.211 → 5.138 | 6.113 | 0.516× / 0.986× | 1.396× / 1.190× |
| Consolidation (s) | — | 0.393 → 0.381 | — | — / 0.969× | — / — |
| Main-file logical extent (MiB) | 1,287.000 → 1,159.000 | 1,288.500 → 1,160.500 | 1,028.250 | 0.901× / 0.901× | 0.887× / 0.886× |
| Scan with reopen and verification (s) | 0.428 → 0.406 | 0.429 → 0.397 | 0.416 | 0.949× / 0.926× | 1.025× / 1.048× |
| Cumulative reopen (s) | 0.009 → 0.009 | 0.009 → 0.009 | 0.016 | 0.983× / 0.971× | 1.797× / 1.811× |
| Inner scan (s) | 0.330 → 0.308 | 0.332 → 0.301 | 0.305 | 0.933× / 0.906× | 0.989× / 1.014× |
| Attributed process writes (MiB) | 4,869.988 → 4,493.750 | 4,880.625 → 4,496.375 | 2,084.250 | 0.923× / 0.921× | 0.464× / 0.464× |
| Process CPU (s) | 3.649 → 3.506 | 3.755 → 3.374 | 5.810 | 0.961× / 0.898× | 1.657× / 1.722× |
| Process energy (J) | 2.863 → 2.737 | 2.895 → 2.718 | 7.301 | 0.956× / 0.939× | 2.668× / 2.687× |
| Process peak RSS (MiB) | 57.391 → 56.156 | 56.172 → 57.047 | 45.766 | 0.978× / 1.016× | 0.815× / 0.802× |

This profile uses 32 independent 32 MiB partitions and one observation per
arm. The contiguous overflow layout removes 128 MiB of main-file extent
in each layout, about 9.9%, with remaining extents around 13% above
reference. Attributed writes decline by 7.7% and 7.9% from prior. The
measured total scans with reopen and verification are 0.406 and 0.397 s
versus 0.416 s for reference. The consolidated inner scan is also below
reference, while delta is close to parity. Both load arms are below the
6.113 s reference for this observation, with unequal prior arm durations.
Peak RSS remains around 56–57 MiB versus 45.766 MiB. The single pairs
establish exact verified extents and these observed timings; repeat the
pairs to assess timing variability.

### Process-exit recovery, 10,000 rows

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Parent elapsed (ms) | 1.951 → 1.928 | 2.212 → 2.159 | 10.724 | 0.988× / 0.983× | 5.552× / 4.973× |
| Reopen (µs) | 265.125 → 263.625 | 267.958 → 274.209 | 553.416 | 0.985× / 1.022× | 2.099× / 1.992× |
| Main-file logical extent (MiB) | 1.031 → 1.031 | 2.219 → 2.219 | 0.121 | 1.000× / 1.000× | 0.117× / 0.055× |
| Process peak RSS (MiB) | 8.172 → 8.266 | 8.359 → 8.438 | 8.188 | 1.011× / 1.009× | 0.991× / 0.972× |

The process-exit recovery oracle verifies the committed value and absent
uncommitted sentinel after reopening. Parent elapsed medians are around
1.9–2.2 ms versus 10.724 ms for reference. The profile preserves each
engine's stated WAL and checkpoint boundary.

### Explicit reclamation, identical warm database images

The separate native probe compares five matched pairs at each scale. Each
arm receives a byte-identical copy of a prior-created ROW table with 30
BIGINT columns and enough dead overflow addresses to admit 255 credits.
The measured interval includes reclamation and durable publication; setup,
copying, reopen and the complete row/byte oracle are outside that interval.
All 20 observations certify exactly 255 new credits and produce identical
main bytes and an empty WAL. The input and result extents are unchanged.

| Live rows | Wall prior → candidate | CPU prior → candidate | RSS prior → candidate | Paired wall C/P |
| ---: | ---: | ---: | ---: | ---: |
| 10,000 | 29.135 → 25.538 ms | 10.683 → 7.033 ms | 10.188 → 10.156 MiB | 0.858× [0.804, 0.882] |
| 100,000 | 96.331 → 58.937 ms | 76.985 → 40.726 ms | 10.172 → 10.156 MiB | 0.608× [0.586, 0.622] |

The 100,000-row paired median CPU ratio is 0.528. The measured process
write traffic is 8,413,184 bytes in both arms. The copied warm fixtures
attribute zero disk-read bytes. The optimization reuses the successful
live census under exact owner, generation and selected address authority;
raw submission and recovery require independent graph checks. The
[archived probe data and commands](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/README.md)
record the bounds and all samples. Persistent incremental retirement and
an allocator free-extent tree remain separate future transitions.

The integrated Release and ASan/UBSan profiles each pass 115 tests.
ThreadSanitizer passes all 35 distinct concurrency-profile tests. Static
analysis completes across all enabled native targets and the revised
metamorphic oracle passes separately with ThreadSanitizer and Debug. The
protected performance qualification remains inconclusive on macOS build
26C91 because the fixed host contract identifies build 26B131. These
observations establish software behavior at their measured boundaries.
The multigeneration WAL, grouped acknowledgement, record-granular conflicts,
general typed segments and full relational optimizer remain open.

## Compact redo, typed primary nodes and checked source reuse, 22 December 2026 {#performance_compact_redo_reuse}

The native paired iteration starts from manifest
`94992fe0b7588f79dbf2e74657d648c0ed4060dcc0ef48d5aad50609e271bf34`
at exact baseline revision `d973c77872e37b33c91cf4a1df7c26ce1989d955`.
All **355 independent native Release observations across 25 profiles** passed
their exact oracles. The offline validator recalculated 3,386 statistics.
Candidate manifest SHA-256
`7e996cf1d037825ef6c1045fb31673bd5136d343c6686d86b61848047cee7e53`.
The [historical paired system report](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/results.md)
retains each profile, matched ratio, observed spread and telemetry. Both arms use Apple
M4 and macOS 27.3.1 (26C91). The host monitor observed no competing native
compiler or build processes during the final run.

The compact resident redo mode omits the verified zero suffix of each
of two to 32 ordered frames when an alternating target saves at least one
16 KiB page. The consecutive stored stream retains the full logical frame
quota, complete after-images, original frame checksums and synchronization
boundaries. Recovery reconstructs and checks the full logical frames before
applying the existing exact recovery authority. Unsupported or unprofitable
plans retain full framing.

A native checked primary-index descent verifies an envelope once. Its
bounded lane memo retains up to four fully checked inline nodes under the
exact binding and epoch; every reached logical request, edge, row and absence
check retains its original admission. The BIGINT leaf coordinate validator
uses native NEON for complete admitted groups, and the typed insertion
planner emits byte-identical nodes directly from its checked spans. The
separate leaf/branch encoder and slot validation controls retain their exact
oracles and paired kernel timings.

The scalar TEXT reader admits up to eight NOT NULL TEXT fields and otherwise
NOT NULL BIGINT with full inline row validation and original decoded-byte,
catalog and work quotas. It borrows the selected predicate field after
complete admission and materializes successful matches or reached matcher
errors through the ordinary decoder. A completed small dense named source
(up to 128 possible RowIds and 16 BIGINT lanes) can reuse its checked values
and identities under the same retained binding. It settles the original
page debit and ended cursor state before copying into the ordinary JOIN
stage. NULL, owner, allowance and unsupported shapes retain ordinary paths.

Tables show arm medians and matched median candidate/prior (C/P) and
reference/candidate (R/C) ratios in the original metric direction. Lower
latency and storage, and higher throughput, are favorable.

### Durable scale and reopen, 1,000,000 rows × 30 columns

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| SQL loading | 355,083 rows/s → 348,013 rows/s | 357,354 rows/s → 348,679 rows/s | 312,363 rows/s | 0.984× / 0.976× | 0.895× / 0.891× |
| Commit and checkpoint | 586.487 ms → 603.752 ms | 586.723 ms → 598.985 ms | 114.562 ms | 1.029× / 1.021× | 0.190× / 0.192× |
| Complete prescribed load | 293,253 rows/s → 287,587 rows/s | 207,493 rows/s → 204,314 rows/s | 301,685 rows/s | 1.000× / 0.985× | 1.044× / 1.467× |
| Consolidation | — | 1,426.635 ms → 1,423.020 ms | — | — / 0.995× | — / — |
| Main-file logical extent | 129.797 MiB → 129.797 MiB | 259.734 MiB → 259.734 MiB | 89.723 MiB | 1.000× / 1.000× | 0.691× / 0.345× |
| Attributed writes per logical byte | 2.941 → 2.941 | 5.883 → 5.883 | 0.881 | 1.000× / 1.000× | 0.300× / 0.150× |
| Process peak RSS | 14.734 MiB → 14.734 MiB | 15.219 MiB → 15.281 MiB | 11.875 MiB | 1.000× / 1.004× | 0.806× / 0.777× |
| Reopen | 0.384 ms → 0.371 ms | 0.390 ms → 0.400 ms | 1.012 ms | 0.959× / 0.968× | 2.819× / 2.418× |
| First filtered SUM | 82.345 ms → 85.149 ms | 73.105 ms → 76.446 ms | 60.392 ms | 1.013× / 1.053× | 0.713× / 0.790× |
| First point lookup | 93.166 µs → 78.125 µs | 163.625 µs → 144.375 µs | 90.833 µs | 0.856× / 0.880× | 1.173× / 0.629× |
| Repeated point lookup P50 | 2.250 µs → 2.291 µs | 2.292 µs → 2.667 µs | 19.875 µs | 1.000× / 1.065× | 8.639× / 7.593× |
| Repeated COUNT P50 | 1.417 µs → 1.000 µs | 1.000 µs → 1.041 µs | 23,697.750 µs | 0.706× / 1.067× | 23,600.959× / 22,764.409× |

Large staged plans retain their normal WAL framing. Main extent and
attributed writes per logical byte remain identical at this scale. SQL
loading remains 11.4% and 11.6% above reference, with modest decreases from
prior. Commit/checkpoint increases by matched ratios 1.029 and 1.021 and
remains about 5.2 times the reference duration. First point lookup improves,
including a delta median below reference. First filtered SUM increases in
both layouts; the consolidated repeated point also has a higher median.

### TEXT access, 10,000 rows and twenty attempts

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Consolidation | — | 11.386 ms → 11.461 ms | — | — / 0.995× | — / — |
| Main-file logical extent | 4.500 MiB → 4.500 MiB | 6.953 MiB → 6.953 MiB | 1.926 MiB | 1.000× / 1.000× | 0.428× / 0.277× |
| Point hit P50 | 31.250 µs → 24.771 µs | 31.645 µs → 24.959 µs | 7.479 µs | 0.810× / 0.791× | 0.302× / 0.298× |
| Point miss P50 | 12.959 µs → 1.625 µs | 13.041 µs → 1.625 µs | 4.604 µs | 0.125× / 0.126× | 2.834× / 2.834× |
| Ordered range P50 | 67.584 µs → 40.979 µs | 66.916 µs → 41.271 µs | 18.104 µs | 0.606× / 0.618× | 0.442× / 0.436× |
| Nonindexed equality P50 | 2.826 ms → 0.951 ms | 2.831 ms → 0.951 ms | 0.502 ms | 0.337× / 0.336× | 0.528× / 0.527× |
| Nonindexed LIKE P50 | 3.386 ms → 1.696 ms | 3.388 ms → 1.694 ms | 0.968 ms | 0.502× / 0.503× | 0.570× / 0.572× |
| UPDATE commit and checkpoint P50 | 12.007 ms → 11.696 ms | 12.469 ms → 12.398 ms | 11.986 ms | 0.974× / 0.992× | 1.025× / 0.967× |
| Process attributed writes | 40.469 MiB → 38.570 MiB | 45.285 MiB → 43.480 MiB | 0.547 MiB | 0.953× / 0.960× | 0.014× / 0.013× |
| Process peak RSS | 17.859 MiB → 18.031 MiB | 18.156 MiB → 18.250 MiB | 12.812 MiB | 1.010× / 1.003× | 0.711× / 0.698× |

The new borrowed multi-TEXT predicate reduces nonindexed equality to 0.951
ms in both layouts from about 2.83 ms, a matched improvement of nearly 3×.
LIKE approximately halves. A retained primary miss reaches 1.625 µs against
4.604 µs for reference, while ordered range falls to around 41 µs. The point
hit, range, equality and LIKE remain about 3.3×, 2.3×, 1.9× and 1.75× the
reference duration respectively. TEXT peak RSS remains higher than reference.

### Partitioned payloads, 1,024 MiB

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Load all partitions | 4.818 s → 4.681 s | 8.126 s → 8.370 s | 6.789 s | 0.971× / 1.030× | 1.450× / 0.811× |
| Consolidation | — | 0.634 s → 0.632 s | — | — / 0.996× | — / — |
| Main-file logical extent | 1,287.000 MiB → 1,287.000 MiB | 1,288.500 MiB → 1,288.500 MiB | 1,028.250 MiB | 1.000× / 1.000× | 0.799× / 0.798× |
| Scan with reopen and verification | 0.434 s → 0.441 s | 0.402 s → 0.418 s | 0.389 s | 1.018× / 1.040× | 0.881× / 0.932× |
| Cumulative reopen | 0.009 s → 0.009 s | 0.009 s → 0.009 s | 0.017 s | 1.007× / 1.043× | 1.805× / 1.869× |
| Inner scan | 0.337 s → 0.343 s | 0.312 s → 0.325 s | 0.289 s | 1.019× / 1.040× | 0.841× / 0.890× |
| Attributed process writes | 4,880.500 MiB → 4,878.000 MiB | 4,885.125 MiB → 4,880.625 MiB | 2,080.734 MiB | 0.999× / 0.999× | 0.427× / 0.426× |
| Process CPU | 3.862 s → 3.762 s | 3.774 s → 3.737 s | 5.822 s | 0.974× / 0.990× | 1.547× / 1.558× |
| Process energy | 2.919 J → 2.898 J | 2.914 J → 2.894 J | 7.291 J | 0.993× / 0.993× | 2.515× / 2.519× |
| Process peak RSS | 56.328 MiB → 56.203 MiB | 56.641 MiB → 56.188 MiB | 46.438 MiB | 0.998× / 0.992× | 0.826× / 0.826× |

This profile uses 32 independent 32 MiB partitions and one observation per
arm. Main extents are identical; delta load reaches 4.681 s versus 6.789 s
for reference, and consolidated load increases by 3.0% from its prior arm.
Scan with reopen/verification reaches 0.441 and 0.418 s versus 0.389 s,
with matched ratios 1.018 and 1.040. CPU and attributed energy remain below
reference; candidate RSS remains around 56.2 MiB versus 46.438 MiB.
Repeat the single pairs to resolve the small timing differences.

### Concurrent read-only service, eight clients

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Read-only throughput, eight clients | 321,497 op/s → 451,205 op/s | 273,986 op/s → 363,965 op/s | 369,614 op/s | 1.402× / 1.314× | 0.820× / 1.016× |
| Read-only P50 | 32.605 µs → 18.250 µs | 39.209 µs → 24.625 µs | 15.125 µs | 0.560× / 0.628× | 0.821× / 0.618× |
| Read-only P99 | 67.666 µs → 59.125 µs | 102.458 µs → 86.000 µs | 84.833 µs | 0.844× / 0.850× | 1.435× / 1.003× |
| Read-only peak RSS | 10.453 MiB → 10.891 MiB | 12.484 MiB → 13.047 MiB | 8.203 MiB | 1.045× / 1.042× | 0.753× / 0.629× |

At eight clients the matched throughput gains are 1.402× and 1.314×.
Delta reaches 122% of reference throughput, consolidated 98.5%. Delta
completion P99 is below reference and consolidated is near parity between
arm medians. Peak RSS increases by around 4.2–4.5% between paired medians
and remains above reference. The profile uses 10,000 rows and 256 attempts
per client.

### Concurrent mixed service, seven readers and one writer

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Writer throughput including checkpoint | 91.26 op/s → 84.02 op/s | 84.31 op/s → 82.76 op/s | 247.88 op/s | 0.961× / 0.956× | 2.950× / 3.093× |
| Mixed read P50 | 38.751 µs → 22.125 µs | 44.459 µs → 25.916 µs | 11.000 µs | 0.562× / 0.583× | 0.497× / 0.439× |
| Mixed read P99 | 591.833 µs → 471.292 µs | 643.500 µs → 444.500 µs | 141.958 µs | 0.821× / 0.702× | 0.251× / 0.305× |
| Mixed write P95 | 12.936 ms → 14.243 ms | 13.085 ms → 14.841 ms | 4.444 ms | 1.084× / 1.153× | 0.312× / 0.288× |
| Mixed attributed process writes | 7.625 MiB → 4.625 MiB | 7.625 MiB → 4.625 MiB | 0.441 MiB | 0.607× / 0.607× | 0.095× / 0.095× |
| Mixed process peak RSS | 10.562 MiB → 10.609 MiB | 13.078 MiB → 12.500 MiB | 7.781 MiB | 1.004× / 0.965× | 0.731× / 0.620× |

The mixed profile uses seven readers, one writer and 32 attempts per
participant. Attributed process writes decline from 7.625 to 4.625 MiB in
both layouts (matched ratio 0.607). Read completion P50 and P99 improve,
while writer rate including checkpoint declines with matched ratios 0.961
and 0.956 and write P95 increases by matched ratios 1.084 and 1.153.
Writer rates are still 34% and 33% of reference. Native acknowledgement
includes full main installation and WAL retirement; the reference rate
includes its final checkpoint.

### Single mutations, 1,000 rows and one hundred attempts

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Durable single UPDATE P50 | 12.745 ms → 13.302 ms | 12.688 ms → 12.735 ms | 11.140 ms | 1.044× / 1.004× | 0.882× / 0.879× |
| Durable single UPDATE P99 | 17.307 ms → 15.329 ms | 15.259 ms → 16.672 ms | 16.844 ms | 0.886× / 1.004× | 1.103× / 1.078× |
| Durable single INSERT P99 | 15.600 ms → 15.681 ms | 15.577 ms → 15.643 ms | 16.952 ms | 1.001× / 1.004× | 1.086× / 1.082× |
| Durable single DELETE P99 | 15.694 ms → 16.902 ms | 15.807 ms → 15.912 ms | 17.858 ms | 1.003× / 1.002× | 1.118× / 1.182× |
| Process attributed writes | 229.516 MiB → 156.090 MiB | 229.992 MiB → 156.469 MiB | 11.734 MiB | 0.680× / 0.680× | 0.075× / 0.075× |
| Process peak RSS | 9.500 MiB → 9.578 MiB | 9.953 MiB → 10.016 MiB | 7.125 MiB | 1.007× / 1.008× | 0.744× / 0.711× |

Attributed writes decline by 32% to 156.090 and 156.469 MiB, still about
13.3 times the reference. All six single-mutation P99 arm medians remain
below the reference, with a higher median for consolidated UPDATE and
delta DELETE relative to the prior arm. UPDATE P50 is higher than prior
in both layouts and remains above reference. The remaining INSERT and
DELETE P50 are also above reference.

### Analytical controls, 100,000 rows

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full materialized scan | 9.649 ms → 10.599 ms | 13.310 ms → 12.985 ms | 10.889 ms | 1.098× / 0.976× | 1.027× / 0.839× |
| Complete nonindexed ordering | 22.630 ms → 22.884 ms | 25.485 ms → 24.956 ms | 33.873 ms | 1.007× / 0.987× | 1.480× / 1.357× |
| Grouped JOIN | 24.909 ms → 25.777 ms | 27.654 ms → 27.771 ms | 23.783 ms | 1.034× / 1.005× | 0.928× / 0.858× |
| Bounded three-relation JOIN | 105.792 µs → 101.583 µs | 195.500 µs → 123.334 µs | 45.458 µs | 0.872× / 0.631× | 0.436× / 0.369× |
| ROW_NUMBER, 128 rows | 95.416 µs → 95.167 µs | 122.625 µs → 121.333 µs | 126.083 µs | 0.997× / 0.989× | 1.306× / 1.043× |
| Process peak RSS | 28.375 MiB → 37.016 MiB | 37.188 MiB → 37.297 MiB | 26.531 MiB | 1.301× / 1.004× | 0.717× / 0.711× |

The bounded three-relation JOIN improves by matched factors 0.872 and
0.631; grouped JOIN has slightly higher arm medians. Delta full scan
increases by a matched ratio of 1.098 yet stays close to reference; both
large ordering and ranking controls have lower arm medians than reference.
Delta analytical peak RSS rises from 28.375 to 37.016 MiB (matched ratio
1.301, observed range 1.006–1.305). The prior arm observations were
36.844, 28.375 and 28.375 MiB; candidate 37.047, 37.016 and 36.922 MiB.
The bounded memo capacity is much smaller than the observed change;
its cause requires isolation. Consolidated RSS remains around 37.3 MiB.

### Analytical controls, 10,000 rows

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full materialized scan | 0.961 ms → 0.939 ms | 1.188 ms → 1.166 ms | 1.043 ms | 0.987× / 0.979× | 1.115× / 0.901× |
| Complete nonindexed ordering | 2.694 ms → 2.646 ms | 2.831 ms → 2.881 ms | 2.435 ms | 0.983× / 1.011× | 0.924× / 0.840× |
| Grouped JOIN | 3.153 ms → 3.133 ms | 3.342 ms → 3.337 ms | 1.856 ms | 0.993× / 0.994× | 0.592× / 0.556× |
| Bounded three-relation JOIN | 73.146 µs → 56.729 µs | 140.146 µs → 86.355 µs | 20.688 µs | 0.777× / 0.598× | 0.361× / 0.241× |
| ROW_NUMBER, 128 rows | 82.750 µs → 80.875 µs | 106.604 µs → 109.188 µs | 96.584 µs | 0.977× / 1.005× | 1.188× / 0.885× |
| Process peak RSS | 11.344 MiB → 11.312 MiB | 13.203 MiB → 13.094 MiB | 9.359 MiB | 0.993× / 0.991× | 0.828× / 0.715× |

The three-relation JOIN reaches 56.729 and 86.355 µs from 73.146 and
140.146 µs, with matched ratios 0.777 and 0.598. It remains about 2.74×
and 4.17× the reference duration. Grouped JOIN changes little and remains
1.69–1.80× reference. The smaller ordering and consolidated ranking
controls remain above reference. The full report retains every small,
cold, fallback and recurrent query control.

## Alternating commits, retained placement and relative row slots, 22 December 2026 {#performance_alternating_placement}

The native paired iteration starts from manifest
`51e3268ae79d383585a694e017157423fc980a0d1f8ce437b350f2b143b03795`
at the locally retained revision `d31846e04f5f00fac4b13ddeea11de848f3f4338`.
All **355 independent native Release observations across 25 profiles** passed
their exact oracles. The offline validator recalculated 3,386 summary rows.
Candidate manifest SHA-256
`94992fe0b7588f79dbf2e74657d648c0ed4060dcc0ef48d5aad50609e271bf34`.
The [retained alternating-placement report](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/results.md)
retains each profile, matched ratio, observed spread and telemetry. Both arms use Apple
M4 and macOS 27.3.1 (26C91); the historical sections retain the absolute
measurements of their respective campaigns. The first complete run passed
its oracles, but its timing observations were rejected when an independent
workspace build overlapped the measurement. The final rerun uses the same
production source with the updated documentation-policy fixture. Its host
monitor observed no competing native build/compiler processes.

The alternating anchor protocol keeps an exact base anchor independently
while installing the successor from the complete synchronized WAL. Ordinary
installation requires three full file synchronization requests and one fewer
16 KiB anchor write. The predecessor descriptor includes exact extent and
mode; stable divergent pairs require the corresponding predecessor and sidecar.
Complete recovery retains dual anchor repair. A row-backed table requesting
COLUMN or HYBRID can consolidate by publishing a checked new descriptor only
when the same physical placement remains admitted under its exact epoch.
Its qualified data edges and logical row versions are retained.

Relative row slots reduce the directory entry from 20 to six bytes using a
checked 16-bit delta RowId, offset and length and an eight-byte base identity
per page.
Record version equals checked page birth; sparse identities retain the
ordinary geometry. The native NEON predicate validates complete eight-slot
byte groups, with the exact scalar initial slot and tail. The isolated
seven-pair native kernel control yields 2.76–2.95× acceleration for 64–776
slots, with independent malformed and extent oracles. This is a kernel-only
measurement. The terminal grouped JOIN replays changes of the qualified
comparison topology to settle its exact grouping debit from bounded repeat
counts; rejected proofs retain original encounter-ordered grouping. An
admitted constructed operand transfers its projection directly after checked
range and result admission.

Tables show arm medians and matched median candidate/prior (C/P) and
reference/candidate (R/C) ratios in the original metric direction. Lower
latency and storage, and higher throughput, are favorable.

### Durable scale and reopen, 1,000,000 rows × 30 columns

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| SQL loading | 352,226 rows/s → 356,133 rows/s | 354,517 rows/s → 358,620 rows/s | 310,771 rows/s | 1.011× / 1.011× | 0.872× / 0.868× |
| Commit and checkpoint | 608.797 ms → 576.305 ms | 618.505 ms → 583.470 ms | 115.333 ms | 0.921× / 0.934× | 0.196× / 0.198× |
| Complete prescribed load | 289,102 rows/s → 294,781 rows/s | 205,627 rows/s → 208,591 rows/s | 299,843 rows/s | 1.016× / 1.022× | 1.019× / 1.437× |
| Consolidation | — | 1,420.212 ms → 1,377.661 ms | — | — / 0.965× | — / — |
| Main-file logical extent | 143.344 MiB → 129.797 MiB | 273.281 MiB → 259.734 MiB | 89.723 MiB | 0.905× / 0.950× | 0.691× / 0.345× |
| Attributed writes per logical byte | 3.121 → 2.941 | 6.063 → 5.883 | 0.881 | 0.942× / 0.970× | 0.300× / 0.150× |
| Process peak RSS | 14.578 MiB → 14.703 MiB | 15.078 MiB → 15.250 MiB | 11.844 MiB | 1.008× / 1.011× | 0.806× / 0.775× |
| Reopen | 0.377 ms → 0.381 ms | 0.391 ms → 0.377 ms | 1.036 ms | 1.001× / 0.962× | 2.647× / 2.763× |
| First filtered SUM | 88.929 ms → 84.822 ms | 71.337 ms → 76.538 ms | 59.669 ms | 0.960× / 1.073× | 0.707× / 0.780× |
| First point lookup | 91.958 µs → 94.000 µs | 160.375 µs → 164.208 µs | 84.291 µs | 1.002× / 1.031× | 0.902× / 0.516× |
| Repeated point lookup P50 | 2.500 µs → 2.750 µs | 2.625 µs → 2.292 µs | 20.000 µs | 1.100× / 0.873× | 7.386× / 8.472× |
| Repeated COUNT P50 | 1.291 µs → 1.292 µs | 1.375 µs → 1.417 µs | 23,615.208 µs | 1.001× / 0.895× | 16,185.886× / 17,394.642× |

The main-file extent falls by 9.5% in delta and 5.0% in consolidated, while
attributed writes per logical byte also decline. SQL loading exceeds the
reference by 14.6% and 15.4%; complete delta loading reaches 98.3% of the
reference rate. Bulk commit/checkpoint remains about five times its duration.
Reopen remains approximately 2.7 times faster than reference. Consolidated
first filtered SUM, warm delta point and process peak RSS have higher arm
medians and warrant regression controls.

### TEXT access, 10,000 rows and twenty attempts

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Consolidation | — | 38.008 ms → 11.383 ms | — | — / 0.285× | — / — |
| Main-file logical extent | 4.641 MiB → 4.500 MiB | 9.828 MiB → 6.953 MiB | 1.926 MiB | 0.970× / 0.707× | 0.428× / 0.277× |
| Point hit P50 | 31.709 µs → 31.459 µs | 31.250 µs → 31.417 µs | 7.354 µs | 0.986× / 1.002× | 0.232× / 0.235× |
| Point miss P50 | 13.125 µs → 13.104 µs | 12.958 µs → 13.083 µs | 4.583 µs | 1.005× / 1.014× | 0.353× / 0.351× |
| Ordered range P50 | 70.605 µs → 67.333 µs | 70.542 µs → 67.084 µs | 17.605 µs | 0.953× / 0.950× | 0.261× / 0.261× |
| Nonindexed equality P50 | 2.976 ms → 2.871 ms | 2.945 ms → 2.831 ms | 0.510 ms | 0.965× / 0.960× | 0.178× / 0.181× |
| Nonindexed LIKE P50 | 3.545 ms → 3.453 ms | 3.565 ms → 3.406 ms | 0.970 ms | 0.982× / 0.969× | 0.281× / 0.285× |
| UPDATE commit and checkpoint P50 | 17.285 ms → 11.421 ms | 16.398 ms → 12.567 ms | 11.977 ms | 0.705× / 0.772× | 1.050× / 0.953× |
| Process attributed writes | 40.781 MiB → 40.469 MiB | 45.883 MiB → 45.285 MiB | 0.547 MiB | 0.992× / 0.987× | 0.014× / 0.012× |
| Process peak RSS | 18.234 MiB → 17.922 MiB | 18.344 MiB → 18.047 MiB | 12.688 MiB | 0.981× / 0.984× | 0.706× / 0.706× |

The checked retained row placement reduces consolidation from 38.008 to
11.383 ms (matched ratio 0.285) and consolidated file extent from 9.828 to
6.953 MiB. UPDATE commit/checkpoint medians are 11.421 and 12.567 ms versus
11.977 ms for reference. Nonindexed equality and LIKE remain about 5.6 and
3.5 times the reference duration; ordered range remains about 3.8 times.

### Partitioned payloads, 1,024 MiB

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Load all partitions | 4.992 s → 4.826 s | 16.333 s → 8.411 s | 7.353 s | 0.967× / 0.515× | 1.523× / 0.874× |
| Consolidation | — | 8.013 s → 0.661 s | — | — / 0.082× | — / — |
| Main-file logical extent | 1,287.000 MiB → 1,287.000 MiB | 2,570.000 MiB → 1,288.500 MiB | 1,028.250 MiB | 1.000× / 0.501× | 0.799× / 0.798× |
| Scan with reopen and verification | 0.446 s → 0.444 s | 0.429 s → 0.411 s | 0.422 s | 0.995× / 0.958× | 0.952× / 1.027× |
| Cumulative reopen | 0.009 s → 0.009 s | 0.009 s → 0.009 s | 0.016 s | 0.991× / 0.950× | 1.673× / 1.785× |
| Inner scan | 0.348 s → 0.346 s | 0.334 s → 0.318 s | 0.311 s | 0.993× / 0.953× | 0.899× / 0.977× |
| Attributed process writes | 4,881.500 MiB → 4,864.988 MiB | 9,755.875 MiB → 4,885.125 MiB | 2,082.078 MiB | 0.997× / 0.501× | 0.428× / 0.426× |
| Process CPU | 3.865 s → 3.862 s | 7.522 s → 3.662 s | 5.780 s | 0.999× / 0.487× | 1.497× / 1.578× |
| Process energy | 2.922 J → 2.923 J | 5.651 J → 2.881 J | 7.222 J | 1.000× / 0.510× | 2.470× / 2.507× |
| Process peak RSS | 56.531 MiB → 56.781 MiB | 56.219 MiB → 56.641 MiB | 46.531 MiB | 1.004× / 1.008× | 0.819× / 0.822× |

This profile uses 32 independent 32 MiB partitions and one paired observation
per arm. Consolidated consolidation falls from 8.013 to 0.661 s (12.1×),
file extent and attributed writes nearly halve, and full loading falls from
16.333 to 8.411 s while reference takes 7.353 s. Delta loading takes 4.826 s.
Both scan-with-reopen/verification medians reach near parity with reference
(0.444 and 0.411 s versus 0.422 s). Consolidated CPU and attributed energy
approximately halve; peak RSS remains around 56.6–56.8 MiB versus 46.5 MiB.
These single paired observations require repeated measurements to resolve
small timing and residency differences.

### Concurrent read-only service, eight clients

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Read-only throughput, eight clients | 316,828 op/s → 319,942 op/s | 276,635 op/s → 273,067 op/s | 357,012 op/s | 1.000× / 1.003× | 1.129× / 1.311× |
| Read-only P99 | 68.583 µs → 70.959 µs | 101.625 µs → 95.791 µs | 83.750 µs | 1.028× / 0.994× | 1.160× / 0.874× |
| Read-only peak RSS | 10.375 MiB → 10.469 MiB | 12.453 MiB → 12.516 MiB | 8.203 MiB | 1.008× / 1.005× | 0.784× / 0.656× |

At eight read-only clients delta throughput reaches 90% of the reference
and consolidated 76%; the delta completion P99 is lower than reference.
Peak RSS remains higher than reference. These profiles use 10,000 rows
and 256 attempts per client.

### Concurrent mixed service, seven readers and one writer

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Writer throughput including checkpoint | 57.51 op/s → 85.91 op/s | 61.59 op/s → 81.28 op/s | 230.18 op/s | 1.444× / 1.320× | 2.508× / 2.832× |
| Mixed read P50 | 39.750 µs → 38.584 µs | 44.833 µs → 38.729 µs | 11.542 µs | 0.971× / 0.875× | 0.299× / 0.287× |
| Mixed read P99 | 544.333 µs → 586.292 µs | 676.834 µs → 643.125 µs | 125.083 µs | 0.979× / 0.967× | 0.275× / 0.194× |
| Mixed write P95 | 19.020 ms → 13.280 ms | 19.100 ms → 15.029 ms | 7.614 ms | 0.699× / 0.765× | 0.542× / 0.476× |
| Mixed process peak RSS | 10.391 MiB → 10.516 MiB | 12.281 MiB → 12.344 MiB | 7.766 MiB | 1.008× / 1.006× | 0.741× / 0.632× |

The mixed profile uses 10,000 rows and 32 attempts per participant, with
seven readers and one writer. Writer throughput including the final
checkpoint improves by matched factors of 1.444 and 1.320, reaching 37% and
35% of the reference rate. Delta read P99 has a higher arm median despite
matched median C/P of 0.979; consolidated reaches 643.125 µs. Both remain
well above reference. Native acknowledgement includes full main installation
and WAL retirement; the reference rate includes its final checkpoint.

### Single mutations, 1,000 rows and one hundred attempts

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Durable single UPDATE P99 | 20.141 ms → 15.771 ms | 20.144 ms → 15.267 ms | 18.007 ms | 0.718× / 0.787× | 1.106× / 1.053× |
| Durable single INSERT P99 | 24.648 ms → 15.537 ms | 20.503 ms → 15.687 ms | 16.961 ms | 0.625× / 0.765× | 1.085× / 1.075× |
| Durable single DELETE P99 | 19.849 ms → 15.729 ms | 19.872 ms → 15.787 ms | 19.922 ms | 0.798× / 0.791× | 1.267× / 1.248× |
| Process attributed writes | 248.301 MiB → 229.484 MiB | 248.809 MiB → 229.992 MiB | 11.734 MiB | 0.924× / 0.924× | 0.051× / 0.051× |

All six measured single mutation P99 medians are below the reference.
The complete single UPDATE, INSERT and DELETE P50 remain above reference,
with UPDATE at 12.440 and 12.762 ms versus 11.004 ms. Attributed process
writes still exceed the reference by about 19.6 times.

### Analytical controls, 100,000 rows

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full materialized scan | 10.980 ms → 10.667 ms | 13.170 ms → 12.141 ms | 10.910 ms | 0.971× / 0.924× | 0.998× / 0.899× |
| Complete nonindexed ordering | 23.146 ms → 23.032 ms | 25.428 ms → 24.797 ms | 34.263 ms | 0.994× / 0.974× | 1.488× / 1.380× |
| Grouped JOIN | 30.363 ms → 25.639 ms | 31.939 ms → 27.417 ms | 23.761 ms | 0.844× / 0.858× | 0.929× / 0.867× |
| Bounded three-relation JOIN | 123.333 µs → 108.417 µs | 206.292 µs → 189.750 µs | 46.709 µs | 0.898× / 0.920× | 0.438× / 0.239× |
| ROW_NUMBER, 128 rows | 92.916 µs → 93.708 µs | 126.833 µs → 124.875 µs | 123.541 µs | 1.031× / 0.985× | 1.333× / 1.021× |
| Process peak RSS | 36.828 MiB → 36.797 MiB | 37.250 MiB → 28.797 MiB | 26.547 MiB | 0.999× / 0.773× | 0.721× / 0.922× |

Grouped JOIN improves by matched ratios of 0.844 and 0.858 and reaches
within 1.08 and 1.15 times the reference duration between arm medians.
Delta scan is near parity; both complete orders and delta ranking outperform
reference, and consolidated ranking is near parity. Consolidated analytical
peak RSS falls from 37.250 to 28.797 MiB while delta remains 36.797 MiB.

### Analytical controls, 10,000 rows

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference | C/P (delta / cons.) | R/C (delta / cons.) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full materialized scan | 0.963 ms → 0.939 ms | 1.187 ms → 1.186 ms | 1.101 ms | 0.975× / 1.004× | 1.178× / 0.928× |
| Complete nonindexed ordering | 2.713 ms → 2.671 ms | 2.941 ms → 2.918 ms | 2.454 ms | 0.989× / 0.990× | 0.919× / 0.841× |
| Grouped JOIN | 3.545 ms → 3.175 ms | 3.732 ms → 3.369 ms | 1.882 ms | 0.902× / 0.898× | 0.594× / 0.560× |
| Bounded three-relation JOIN | 79.520 µs → 70.416 µs | 150.958 µs → 142.292 µs | 20.750 µs | 0.900× / 0.940× | 0.288× / 0.143× |
| ROW_NUMBER, 128 rows | 83.270 µs → 81.479 µs | 111.626 µs → 108.750 µs | 94.875 µs | 0.964× / 0.978× | 1.169× / 0.870× |
| Process peak RSS | 11.328 MiB → 11.328 MiB | 13.031 MiB → 13.125 MiB | 9.328 MiB | 1.001× / 1.010× | 0.822× / 0.710× |

At this smaller extent the grouped JOIN remains 1.69–1.79 times the
reference duration. The bounded three-relation JOIN remains about 3.39 and
6.86 times the reference. Consolidated full scan/ranking and both nonindexed
orders also remain above the reference. The full report retains every small,
cold, fallback and recurrent query control.

## Narrow rows, TEXT execution and durable I/O, 22 December 2026 {#performance_narrow_text_durable}

The paired native system iteration uses the exact compact-overlap baseline
manifest `e771c3ada4279a97b31f55ea8b410950427aedecebc758875d97dc97cd4a9620` at the locally
retained baseline revision `c10331cd26c2d4dcdd9d8b63ac368c1a7a302d6f`.
All **355 independent native Release observations across 25 profiles**
passed their original exact oracles. The independent validator recalculated
3,386 statistical summary rows. Candidate manifest SHA-256
`51e3268ae79d383585a694e017157423fc980a0d1f8ce437b350f2b143b03795`.
The [retained narrow-row report](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/results.md)
retains the measured input shapes, matched ratios, observed spread and process telemetry.

The native open path retains an existing checked empty WAL handle and defers its
file synchronization until the first otherwise-admitted write, before any
arming or private publication transition. Namespace synchronization and the
four armed durability boundaries retain their original ordering. The trial
sparse resident WAL transfer was removed after the native
rejected design evaluation in [ADR 0073](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0073-v3-sparse-canonical-wal.md).
The ordinary complete-frame transfer remains the durable path. The checked overflow reader
coalesces at most eight consecutive admitted references in a private window.
Logical read debit and first reached role/body validation remain ordered.

The new inline row carrier admits at least eight nonnullable BIGINT columns,
storing exact signed 16-bit words when at most one lane requires a full
signed 64-bit exception.
The exceptional coordinate is checked before access. Native ARM64 widening,
constant-stride projections and the original full-width fallbacks share the
same logical nine-byte cell charge. A completed checked monotone TEXT-key
observation can admit a short exact ordered range on the same immutable owner.
The native owning full identity ordered TEXT result reuses its final row vector
and in-place checked ordering without an additional private spill copy.

### Durable scale and reopen, 1,000,000 rows × 30 columns

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| SQL loading | 346,557 rows/s → 348,680 rows/s | 345,111 rows/s → 350,879 rows/s | 306,817 rows/s |
| Commit and checkpoint | 651.212 ms → 603.991 ms | 673.973 ms → 611.823 ms | 122.812 ms |
| Complete prescribed load | 282,746 rows/s → 287,984 rows/s | 200,187 rows/s → 203,857 rows/s | 295,803 rows/s |
| Consolidation | — | 1,432.973 ms → 1,443.030 ms | — |
| Main-file logical extent | 193.188 MiB → 143.344 MiB | 323.125 MiB → 273.281 MiB | 89.723 MiB |
| Attributed writes per logical byte | 3.775 → 3.121 | 6.718 → 6.063 | 0.881 |
| Process peak RSS | 14.672 MiB → 14.453 MiB | 15.203 MiB → 15.031 MiB | 11.891 MiB |
| Reopen | 6.020 ms → 0.349 ms | 3.892 ms → 0.401 ms | 0.998 ms |
| First filtered SUM | 96.127 ms → 84.158 ms | 75.535 ms → 71.835 ms | 59.915 ms |
| First point lookup | 89.625 µs → 87.208 µs | 158.416 µs → 164.583 µs | 94.500 µs |
| Repeated point lookup P50 | 2.209 µs → 2.666 µs | 2.500 µs → 2.167 µs | 22.250 µs |
| Repeated COUNT P50 | 1.333 µs → 1.333 µs | 1.292 µs → 1.125 µs | 24,564.500 µs |

At the million-row extent, main-file logical length decreases by 25.8%
and 15.4%. Reopen reaches 0.349 and 0.401 ms against 0.998 ms for the
reference. The first otherwise-admitted write after reopen settles the
deferred synchronous action. Its complete latency merits a dedicated
measurement. The repeated delta point lookup and first consolidated
point lookup have higher medians and remain regression controls.

### TEXT access and partitioned payloads

The TEXT query profile uses 10,000 rows and twenty attempts, with ordered
ranges of up to 32 rows.

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Point hit P50 | 30.708 µs → 31.896 µs | 30.958 µs → 31.042 µs | 7.208 µs |
| Point miss P50 | 12.917 µs → 13.396 µs | 13.042 µs → 13.021 µs | 4.666 µs |
| Ordered range P50 | 3,022.792 µs → 70.750 µs | 3,076.854 µs → 71.209 µs | 17.604 µs |
| Durable UPDATE with checkpoint P50 | 16.470 ms → 16.553 ms | 16.400 ms → 15.817 ms | 11.977 ms |
| Process attributed writes | 40.781 MiB → 40.781 MiB | 45.883 MiB → 45.883 MiB | 0.547 MiB |
| Process peak RSS | 18.312 MiB → 18.297 MiB | 18.328 MiB → 18.422 MiB | 12.891 MiB |

The ordered TEXT range is 42.7 and 43.2 times faster between the medians,
with matched paired ratios of 0.0234 and 0.0231. The measured query
sequence can reuse the completed immutable primary-order observation.
The first cold observation and nonindexed TEXT predicates retain separate
costs. The reference range remains about four times faster.

The second profile uses 1 GiB of logical TEXT payload.

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Load all partitions | 5.179 s → 5.183 s | 14.605 s → 16.287 s | 6.776 s |
| Scan with reopen and verification | 1.250 s → 0.451 s | 3.333 s → 1.368 s | 0.450 s |
| Cumulative reopen | 0.148 s → 0.009 s | 0.330 s → 0.032 s | 0.018 s |
| Inner scan | 1.016 s → 0.348 s | 2.912 s → 1.246 s | 0.327 s |
| Attributed process writes | 5,905.750 MiB → 4,881.500 MiB | 10,769.613 MiB → 9,755.875 MiB | 2,084.250 MiB |
| Process CPU | 4.555 s → 3.852 s | 8.524 s → 7.624 s | 5.856 s |
| Process energy | 3.458 J → 2.927 J | 6.388 J → 5.698 J | 7.160 J |
| Process peak RSS | 54.250 MiB → 56.281 MiB | 55.203 MiB → 56.391 MiB | 45.672 MiB |

The large control uses 1,024 MiB in 32 independent
32 MiB partitions, with one observation per arm and a separate 32 MiB profile.
The complete delta scan reaches near parity with the reference (0.451
and 0.450 s). The consolidated scan reaches 1.368 s, about 3.04 times
the reference duration. Consolidated loading increases by 11.5% and
the peak RSS increases by 2.031 and 1.188 MiB across the two layouts.
These single paired observations preserve their distinct load, reopen,
scan, RSS and resource boundaries and warrant additional repetitions.
The previous comprehensive 17 GiB population
retains its immutable historical report. Filesystem caches are managed by the OS.

### Concurrent service and single mutations

The concurrent profiles use 10,000 rows with 256 read-only or 32 mixed
attempts per client. The single-mutation profile uses 1,000 rows and 100 attempts.

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Read-only throughput, eight clients | 295,149 op/s → 296,781 op/s | 246,818 op/s → 237,739 op/s | 361,859 op/s |
| Read-only P99 | 129.750 µs → 142.667 µs | 164.208 µs → 187.125 µs | 89.208 µs |
| Read-only peak RSS | 10.484 MiB → 10.453 MiB | 12.531 MiB → 12.469 MiB | 8.328 MiB |

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Writer throughput including checkpoint | 63.40 op/s → 65.35 op/s | 63.69 op/s → 62.57 op/s | 250.72 op/s |
| Mixed read P99 | 523.959 µs → 596.500 µs | 669.541 µs → 649.375 µs | 119.292 µs |
| Mixed write P95 | 16.854 ms → 17.096 ms | 19.003 ms → 17.020 ms | 4.041 ms |
| Mixed process peak RSS | 10.656 MiB → 10.516 MiB | 12.391 MiB → 12.375 MiB | 7.859 MiB |

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Durable single UPDATE P99 | 22.779 ms → 20.574 ms | 20.471 ms → 20.226 ms | 18.071 ms |
| Durable single INSERT P99 | 21.470 ms → 21.642 ms | 21.745 ms → 20.854 ms | 16.633 ms |
| Durable single DELETE P99 | 19.904 ms → 19.948 ms | 20.814 ms → 21.848 ms | 16.946 ms |
| Process attributed writes | 248.270 MiB → 248.301 MiB | 248.809 MiB → 248.777 MiB | 11.734 MiB |

At eight read-only clients the throughput reaches 82% and 66% of reference.
Completion P99 increases, with matched median ratios of 1.196 and 1.140.
The mixed writer rate includes the reference's final checkpoint. Each
native acknowledgment includes complete main installation and WAL retirement.

### Analytical controls, 100,000 rows

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Full materialized scan | 11.076 ms → 11.038 ms | 11.785 ms → 13.119 ms | 11.026 ms |
| Complete nonindexed ordering | 23.315 ms → 23.312 ms | 24.864 ms → 25.075 ms | 33.778 ms |
| Grouped JOIN | 29.599 ms → 29.407 ms | 30.427 ms → 30.998 ms | 23.481 ms |
| Bounded three-relation JOIN | 135.625 µs → 137.875 µs | 196.084 µs → 208.167 µs | 43.125 µs |
| ROW_NUMBER, 128 rows | 95.625 µs → 96.083 µs | 124.042 µs → 127.667 µs | 137.250 µs |
| Process peak RSS | 36.859 MiB → 36.891 MiB | 28.781 MiB → 37.312 MiB | 26.578 MiB |

The consolidated analytical scan and three-relation JOIN have higher
observed median durations. Consolidated peak RSS rises from 28.781 to
37.312 MiB, with a paired ratio of 1.296 [1.003, 1.299]. The prior
consolidated measurements range from 28.750 to 37.188 MiB and the
candidate measurements from 37.312 to 37.344 MiB. The observed change
requires further isolation. The complete report retains every profile
and the observed paired spread, including small-input, cold, fallback
and recurrent query controls.

## Compact rows and durable read overlap, 21 December 2026 {#performance_compact_overlap}

The paired native system iteration compares the exact published source
`30ca77d2ab483967a78c1526266ab0fe849c64bd` with the candidate.
All **355 independent native Release observations across 25 profiles**
passed their original exact oracles. The offline validator independently
recalculated 3,386 statistical summary rows. Candidate manifest SHA-256
`e771c3ada4279a97b31f55ea8b410950427aedecebc758875d97dc97cd4a9620`.
The [retained compact-overlap report (immutable Git archive)](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/results.md)
retains every profile, process resource counter, matched ratio and observed spread.

The durable writer retains independent writer ownership. For an admitted
fresh tail or qualified predecessor RootSet replacement, it releases the
shared file-admission gate during checked WAL and main-file transport,
then reacquires it before publication or poison settlement. Readers can
continue on their retained immutable epochs during that interval. Other
reused destinations keep exclusive file access. The existing durable
acknowledgment sequence retains its four synchronization boundaries.

The fixed-width row packer admits a lossless compact signed carrier when
all cells fit 32 bits and the nonnullable BIGINT schema has at least three
columns within the existing inline width. An ARM64 native kernel checks
signed narrowing and widens checked compact words. All logical BIGINT
cell budget charges remain nine bytes. Compact row-directory leaf entries
use 33 bytes instead of 48, retaining every original coordinate. A new
column-segment geometry packs three adjacent 256-row witness tiles into
one checked page and groups multiple encoded columns into one carrier
within the admitted logical directory leaf. The point-page memo admits
recurring distinct keys after a completed checked point history.

### Concurrent read and write service, 10,000 rows

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Read-only throughput, eight clients | 295,213 op/s → 304,907 op/s | 255,992 op/s → 275,203 op/s | 361,909 op/s |
| Read-only completion P99 | 70.542 µs → 74.959 µs | 78.750 µs → 96.959 µs | 82.833 µs |
| Read-only process peak RSS | 10.781 MiB → 10.438 MiB | 13.797 MiB → 12.391 MiB | 8.188 MiB |

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Mixed writer throughput including checkpoint | 62.06 op/s → 60.90 op/s | 59.49 op/s → 61.49 op/s | 248.31 op/s |
| Mixed read completion P50 | 87.459 µs → 37.834 µs | 16,029.021 µs → 44.854 µs | 13.688 µs |
| Mixed read completion P95 | 61,980.084 µs → 156.625 µs | 49,502.250 µs → 173.834 µs | 77.084 µs |
| Mixed read completion P99 | 91,750.417 µs → 393.333 µs | 67,618.375 µs → 634.667 µs | 134.083 µs |
| Mixed process peak RSS | 11.234 MiB → 10.484 MiB | 13.906 MiB → 12.297 MiB | 7.750 MiB |

Mixed read completion P99 decreases by factors of 233.3 and 106.5 between the medians.
The writer continues to acknowledge each complete durable native commit,
including main-file installation and WAL retirement. The reference
acknowledges durable WAL commits and checkpoints at the end of the profile.
The writer rate includes that final checkpoint. Read-only throughput,
mixed completion and writer service retain separate measured populations.

### Durable scale, 1,000,000 rows × 30 columns

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| SQL loading | 341,868 rows/s → 350,244 rows/s | 346,162 rows/s → 349,031 rows/s | 309,809 rows/s |
| Commit and checkpoint | 902.535 ms → 665.607 ms | 913.105 ms → 670.399 ms | 108.295 ms |
| Durable loading before consolidation | 258,872 rows/s → 284,399 rows/s | 262,382 rows/s → 282,620 rows/s | 299,717 rows/s |
| All prescribed loading phases | 258,872 rows/s → 284,399 rows/s | 175,996 rows/s → 202,033 rows/s | 299,717 rows/s |
| Consolidation | — | 1,873.634 ms → 1,434.948 ms | — |
| Main-file logical extent | 354.984 MiB → 193.188 MiB | 743.922 MiB → 323.125 MiB | 89.723 MiB |
| Attributed writes per logical byte | 5.894 → 3.775 | 12.232 → 6.718 | 0.881 |
| Process peak RSS | 14.656 MiB → 14.625 MiB | 15.438 MiB → 15.344 MiB | 11.938 MiB |
| First filtered SUM | 161.705 ms → 100.030 ms | 102.912 ms → 79.804 ms | 59.516 ms |
| Repeated COUNT P50 | 1.209 µs → 1.375 µs | 1.334 µs → 1.458 µs | 23,561.000 µs |
| First point lookup | 102.083 µs → 95.709 µs | 311.959 µs → 159.208 µs | 76.750 µs |
| Repeated point lookup P50 | 2.250 µs → 2.458 µs | 2.542 µs → 3.208 µs | 21.375 µs |
| First ordered range, 128 rows | 198.750 µs → 196.917 µs | 649.333 µs → 392.625 µs | 169.167 µs |
| Reopen | 5.374 ms → 6.000 ms | 4.911 ms → 5.144 ms | 0.968 ms |

The measured main-file lengths change by -45.6% and -56.6%, with attributed
write traffic per logical byte changing by -35.9% and -45.1%. Commit and
checkpoint change by -26.3% and -26.6%. The first filtered SUM medians
change by -38.1% and -22.5%. The complete report retains cold and
warm variations and every measured resource counter.

### Analytical and mutation controls

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Full materialized scan | 17.948 ms → 10.614 ms | 19.553 ms → 13.197 ms | 10.969 ms |
| Complete nonindexed ordering | 34.618 ms → 23.437 ms | 35.279 ms → 25.452 ms | 33.856 ms |
| Grouped JOIN | 62.401 ms → 28.266 ms | 64.490 ms → 30.355 ms | 23.701 ms |
| Bounded three-relation JOIN | 123.416 µs → 114.042 µs | 214.333 µs → 202.250 µs | 45.583 µs |
| ROW_NUMBER, 128 rows | 101.625 µs → 90.042 µs | 133.583 µs → 124.292 µs | 129.167 µs |
| Analytical process peak RSS | 36.781 MiB → 36.844 MiB | 37.125 MiB → 37.234 MiB | 26.516 MiB |

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Durable single UPDATE P99 | 19.181 ms → 18.523 ms | 17.489 ms → 18.537 ms | 14.906 ms |
| Durable single INSERT P99 | 19.468 ms → 18.585 ms | 18.575 ms → 18.820 ms | 15.973 ms |
| Durable single DELETE P99 | 19.673 ms → 19.752 ms | 18.117 ms → 19.821 ms | 15.971 ms |

The bounded signed JOIN matcher reuses checked match runs. The terminal
independent grouped SUM/COUNT path records the exact ordered subtotal or
first overflow from the checked match encounter, preserving the original
SQL work debit at demand and omitting redundant member replay. Dense
identity projections transfer native signed lanes directly into the
owning result and packed ordering carrier.

### Partitioned TEXT controls

| Indicator and boundary | V3 delta before → after | V3 consolidated before → after | External reference |
| --- | ---: | ---: | ---: |
| Load all partitions | 4.991 s → 5.220 s | 15.632 s → 15.689 s | 6.724 s |
| Scan with reopen and verification | 1.280 s → 1.633 s | 1.868 s → 1.834 s | 0.407 s |
| Process CPU | 4.498 s → 4.480 s | 8.099 s → 8.019 s | 5.776 s |
| Process-attributed energy | 3.418 J → 3.419 J | 6.141 J → 6.106 J | 7.152 J |
| Process peak RSS | 54.234 MiB → 54.250 MiB | 54.297 MiB → 54.281 MiB | 45.625 MiB |
| Main-file lengths | 1,287.000 MiB → 1,287.000 MiB | 2,570.000 MiB → 2,570.000 MiB | 1,028.250 MiB |

The large control uses 1,024 MiB across 32 independent 32 MiB partitions,
with one observation per arm at that extent and a separate 32 MiB control.
The historical system campaign below includes its distinct 17 GiB
population. The delta scan-with-reopen increases by 27.5% in this single
pair. Its cumulative reopen time increases from 164.406 to 530.384 ms,
while the inner scan time decreases from 1.028 to 1.011 s. This makes
reopen an important control for the next measurement. Four-client
read-only completion P99 in consolidated storage increases from 54.875
to 75.958 µs. The repeated COUNT and point lookup at a million rows,
the initial reopen, and the consolidated single CRUD completion P99
also have higher medians. Process telemetry and reopen results retain
their original boundaries. Filesystem caches are managed by the operating
system.

## Concurrent read and durable commit iteration, 20 December 2026 {#performance_system_iteration}

This iteration compares the exact published analytical revision
`93773cc7d82d485f4101a90e3c3742e0a5db51c7` against the optimized V3 source.
All **355 independent native Release observations across 25 profiles** passed
their exact oracles. The offline validator independently recalculated 3,386
statistical summary rows. The [historical full matrix](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/results.md) covers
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
measurements suggest the following work order. Each change requires its own
correctness checks, algorithmic bounds and matched performance evidence.

| Priority | Observed gap and work to investigate |
| --- | --- |
| 1. Broader durable checkpoint and group composition | Independent grouped publication and optional deferred home checkpoints reach 377.98 op/s against 248.72 on the dedicated 100k eight-writer steady fixture. Ordinary mixed service remains 91.28 and 92.61 op/s against 250.23; 1M commit/checkpoint takes 577.641 and 594.486 ms against 114.163 ms. Extend admission and qualify the default path, exact predicate and absence validation, and ordered checkpoint maintenance. |
| 2. Persistent indexing and general relational planning | The two-BIGINT physical pair index reaches 27.417 µs at 100k against 7.000 µs, while its missed tuple requires 12.608 ms against 0.0056 ms and key-changing UPDATE preparation takes 112.527 ms against 0.0203 ms. The ordinary three-table JOIN reaches 85.917 and 120.583 µs against 48.250 µs. Develop incremental tuple writes, prefix/range and absence proofs, secondary indexes, typed operators and measured cost planning. |
| 3. Typed, adaptive incremental placement and memory | Bounded mixed dirty groups at 1M × 8 reduce added pages from 4,838 to 11, keeping all one million row versions. Peak RSS increases from 14.672 to 17.031 MiB. Mixed UPDATE placement, gapped groups, variable-width and approximate codecs, segment statistics, memory management and background scheduling remain open. Ordinary 100k analytical peak RSS remains 37.438 and 37.703 MiB against 26.547 MiB. |
| 4. Persistent extent and retirement authority | In the preceding campaign the 999,999-row second reclamation census improves from 392.098 to 13.655 ms after a disjoint mutation, with exact matching file bytes. Persisted generation-ordered retirement, incremental catalog extent and full index closure/rank witnesses remain important to eliminate repeated cold validation and enable bounded background maintenance. |
| 5. Mixed read tails, first SUM and file extent | Ordinary mixed read P99 reaches 344.875 and 426.750 µs versus 110.417 µs. First filtered SUM at 1M takes 82.829 and 75.197 ms against 59.850 ms. Million-row main-file extents are 129.812 and 240.500 MiB versus 89.723 MiB. The single-pair 1 GiB consolidated load regression from 4.896 to 7.323 s needs repeated controls. |

Keep single keyed mutations, warm published-owner COUNT, repeated exact
queries, SQL loading, reopen, TEXT misses, contiguous overflow extent,
retained row placement, bounded source reuse and read-only scaling as
explicit regression controls. Repeat batch INSERT and DELETE, short batch
UPDATE, mixed writer latency, first filtered SUM, analytical RSS and large
single-pair controls alongside the protected workload matrix. Retain the
actual host, source identity, oracles, durable boundary, raw observations,
median, observed spread and process telemetry before updating the baseline.
The @ref performance_results "complete paired report" contains the full
workload matrix and definitions.

The native resource counters describe process attribution. Their block
operation rate is a proxy; the measured million-row block-operation median
is zero for each engine. Device IOPS, physical write amplification,
whole-system energy, BLOB workloads and audited official industry benchmark
compliance require separate measurement and qualification. CPU and energy
include the stated process boundaries. Service-rate measurements from serial
samples and simultaneous client throughput each retain their own definition.

## Verification and release status {#performance_verification}

The latest bounded-predicate iteration passes 129/129 Release, ASan/UBSan and
instrumented coverage tests, 49/49 ThreadSanitizer inventory cases and 10,563
bounded fuzz runs. All 621 local observations are retained with exact candidate
source identity and independent report validation. The protected admission
remains inconclusive on host 26C91 versus required 26B131.

The deferred-home, independent exact-hit publication, mixed placement and
physical pair-index iteration accepts 606 native timing observations. The
final Release and ASan/UBSan profiles each pass 129/129 tests and their
installed consumers. All 49 ThreadSanitizer inventory cases and all enabled
native static-analysis targets pass.
Instrumented coverage passes 129/129 tests with 146 raw profiles across 49
separate executable scopes. The final coverage-only CMake attribution fix
preserves the measured native binaries and compile commands.
Bounded fuzzing passes 10,594 runs, including the deferred prefix and
composite-index seeds. Two supplemental instrumented group-deferred
schedules verify zero conflicts, four UPDATE generations and every reopened
cell without race diagnostics.
The bounded deferred checkpoint transition model enumerates 181 states
and 457 transitions under its finite admission and crash-cut abstraction.
The [qualification record](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/README.md)
binds the measured source, exact oracles and native verification.
The protected performance gate remains inconclusive because the recorded
host build 26C91 differs from the pinned 26B131.

The checked catalog census, counted row directory, packed JOIN and
incremental reachability iteration accepts 715 native timing observations
and separate exact I/O witnesses. The measured candidate passed 126/126
Release and ASan/UBSan tests. The static analyzer identified an ownership
interface that expressed two member extractions through the same rvalue
writer. The final explicit member extraction compiles to the exact same
complete Release object; all 159 compile commands match after normalizing
the private build path. Final Release and ASan/UBSan each pass 126/126 and
both installed consumers pass. ThreadSanitizer passes all 46 distinct
final inventory cases within their original deadlines. All enabled native
static-analysis targets pass with LLVM 23.1.7 after the correction. Coverage passes 126/126 tests
with 143 profiles and 49 separate executable scopes. Bounded ASan/UBSan
fuzzing passes 10,000 SQL, 906 ordinary paged-file, and 6,142 supplemental
counted-directory codec and rank-path executions. The evidence records
remaining unmapped branch directions and physical qualification obligations.
The final verification source manifest is
`c6b2f1bf81cd2cb6dde5ae3abea4db45fa15e5b5f9efeb9e9c00c9f62ee98e63`.
The [qualification record](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/README.md)
retains the measured source, exact final correction, binary equality proof,
raw observations and verification logs. The protected host gate remains
inconclusive.

The group/COW and incremental execution iteration accepts 930 native
timing observations and six separate exact I/O witnesses. The measured
candidate passed 119/119 Release and ASan/UBSan tests. The original
ThreadSanitizer selection passed 37/39, with the cumulative compound JOIN
and catalog writer cases reaching their 60-second deadlines. Separate
test cases preserve their assertions and deadlines. The final Release and
ASan/UBSan suites each pass 125/125 and both installed consumers pass.
All 45 distinct final ThreadSanitizer inventory cases pass across two
selections, with the native-format fixture repeated. All enabled native
static-analysis targets pass with LLVM 23.1.7, including the final test
routing rechecks. Coverage passes 125/125 tests and reports 49 independent
executable scopes. The existing bounded fuzz harnesses pass 10,000 SQL and
1,009 ordinary paged-file executions. Targeted coverage residuals are
explicitly recorded; mode-specific fuzz seeds and physical durability
qualification remain open.

The final verification source manifest contains 267 paths. Its changes
relative to the measured source involve two test files and the two CMake
registration and coverage-routing files. The final 159 Release compile
commands match after normalizing the private build path, apart from the
embedded Git revision metadata of the standalone comparison benchmark.
The protected host gate remains inconclusive. The
[qualification record](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/README.md)
retains both source identities, all accepted observations, exact witnesses,
branch coverage review and reproducible verification commands.

The durable-prefix, sparse-publication and typed-execution iteration accepts
755 native paired or dedicated observations. The final Release and ASan/UBSan
suites each pass 118/118. ThreadSanitizer covers all 38 final inventory cases across two
selections, with the native-format fixture repeated. The original combined
execution and join-coordinate cases reached their 60 s timeouts. Their
existing assertions are assigned to five separate cases with unchanged
timeouts, all passing. The original public V3 case passed in 38.41 s.
All enabled native static-analysis targets pass, including the final
recheck of the changed test routing. The two CMake files change only CTest
registration and coverage routing, and the 203 measured source and benchmark
paths remain byte-identical. All 159 Release compile commands match after
normalizing the private build path. The corresponding [qualification record](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/README.md)
retains the exact measured patch, final test-only refinement, manifests,
oracles and logs. The fixed protected host gate remains inconclusive, and
physical device qualification remains open.

The compact-redo and checked-source reuse iteration passed all 113 Release
and 113 ASan/UBSan tests. All 35 distinct ThreadSanitizer inventory
cases passed across two selections, with the shared native-format fixture
repeated. The execution, ranking and group coordinate cases completed in
52.50, 40.25 and 46.76 s within the original timeouts. All enabled native
static-analysis targets passed with LLVM 23.1.7. The native fault witnesses
compare exact stored compact redo with the reconstructed full logical
stream, partial frames, recovery binding, the alternating predecessor
and ordinary fallback. The [historical evidence](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/README.md)
retains the final 40-observation smoke, 355 accepted paired observations,
source identities, separate native kernel and direct encoder controls,
first-error oracles and exact reproducible commands. The fixed protected
host admission remains inconclusive on macOS build 26C91.

The alternating-anchor, retained-placement and relative-slot iteration
passed all 113 Release and 113 ASan/UBSan tests. All 35 distinct
ThreadSanitizer inventory cases passed across two selections with the
shared format fixture repeated. The execution, ranking and group
coordinate cases completed in 58.40, 43.79 and 46.74 s within the
original timeouts. All enabled native static-analysis targets passed
with LLVM 23.1.7. The native fault witnesses verify 13 reached commit
cuts, recovery and a successful commit trace with three armed file
synchronizations. The final source manifest differs from the original
quality-checked manifest only in a documentation-policy test fixture,
which passed its separate check. The [alternating-placement evidence](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-alternating-placement-2026-12-22/README.md)
retains the exact source identities, the final 40-observation smoke
control and 355 validated native performance observations. The first
full timing run was superseded after a concurrent workspace began
native analysis. The repeated campaign monitored native build activity
and detected none. The fixed protected host admission remains
inconclusive on macOS build 26C91.

The narrow-row, TEXT and durable-I/O iteration passed all 113 Release
and 113 ASan/UBSan tests. All 35 distinct ThreadSanitizer inventory cases
passed across two selections with the shared format fixture repeated.
The final execution, ranking and group coordinate cases completed in
56.98, 44.48 and 46.16 s within the original timeouts. The deterministic
durable read overlap and first pre-arm synchronization fault controls
passed. All enabled native static-analysis targets passed with LLVM
23.1.7. The [narrow-row evidence](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/README.md)
retains the exact source identities, the final 40-observation smoke
control and the complete accepted matched performance measurements. The
protected host admission remains inconclusive on macOS build 26C62.

The compact-overlap iteration passed all 113 Release and 113 ASan/UBSan
tests. All 35 distinct ThreadSanitizer inventory cases passed across two
selections, with the format fixture repeated. The final execution, ranking
and group coordinate cases completed in 55.07, 44.48 and 47.02 s within
their original timeouts. The deterministic durable read overlap case
passed. All enabled native static-analysis targets passed with LLVM 23.1.7.
The [compact-overlap evidence (immutable Git archive)](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/README.md)
retains the exact source identities, test fixture corrections for the new
leaf geometry, the 40-observation final smoke control, and the complete
matched performance observations. The protected host admission remains
inconclusive on macOS build 26C62.

The system iteration passed 112 Release and 112 ASan/UBSan tests.
The complete 34-case ThreadSanitizer inventory passed across its two
selections. The final coordinate cases completed in 47.10 and 46.68 s,
and the final public database fixture passed in 44.26 s. Static analysis
initially identified a redundant local constant in the new reader fixture.
The fixture now uses the identical SQL text directly in the reader lambda,
with unchanged assertions and input. All enabled native static-analysis
targets and the Debug and race checks for the final fixture passed.
The [system evidence](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/README.md)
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
