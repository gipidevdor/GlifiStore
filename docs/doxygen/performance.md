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

## Narrow rows, TEXT execution and durable I/O, 22 December 2026 {#performance_narrow_text_durable}

The paired native system iteration uses the exact compact-overlap baseline
manifest `e771c3ada4279a97b31f55ea8b410950427aedecebc758875d97dc97cd4a9620` at the locally
retained baseline revision `c10331cd26c2d4dcdd9d8b63ac368c1a7a302d6f`.
All **355 independent native Release observations across 25 profiles**
passed their original exact oracles. The independent validator recalculated
3,386 statistical summary rows. Candidate manifest SHA-256
`51e3268ae79d383585a694e017157423fc980a0d1f8ce437b350f2b143b03795`.
The @ref performance_results "complete paired system report" retains the measured
input shapes, matched ratios, observed spread and process telemetry.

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
The [retained compact-overlap report](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-compact-overlap-2026-12-21/results.md)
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
system measurements suggest the following work order. Each proposed
improvement requires its own correctness checks, algorithmic bounds and
matched performance evidence.

| Priority | Observed gap and work to investigate |
| --- | --- |
| 1. Commit, file space and write traffic | Million-row commit and checkpoint take 4.92 and 4.98 times the reference duration, with logical file lengths at 1.60 and 3.05 times. Mixed writer throughput remains about 25% of reference. Examine redundant anchor refinement, durable multi-generation redo with checked read-through and bounded checkpoints, further lossless compact layouts and reclamation. The sparse resident WAL trial was rejected. Preserve every acknowledged durability guarantee, recovery authority and fault outcome. |
| 2. Initial reads and partitioned TEXT | Million-row reopen now reaches 0.349 and 0.401 ms against 0.998 ms, and the 10,000-row ordered TEXT range is about four times the reference after a more than 42-fold reduction. The 1 GiB delta scan is near parity, while consolidated scan is about 3.04 times the reference. Repeat the large single-pair observation, investigate consolidated loading, nonindexed TEXT predicates and cold point/range access, and measure first post-reopen commit. Preserve complete cold-owner and page checks. |
| 3. Concurrent service | At eight read-only clients throughput reaches 82% and 66% of reference. Mixed read P99 reaches 596.500 and 649.375 µs against 119.292 µs. Investigate read-only tail regressions, varying-key service and consolidated mutation latency. Extend overlap admission to demonstrably disjoint durable destinations under the same writer authority, epoch ownership, poison and race contracts. |
| 4. JOIN and grouped aggregation | At 100,000 rows grouped JOIN is within factors of 1.25 and 1.32 of reference, while the three-relation JOIN remains about 3.20 and 4.83 times the reference duration. At 10,000 rows grouped JOIN remains close to twice the reference duration. Extend cardinality and checked fold strategies to qualified wider keys and multi-relation plans, preserving output bounds, work debit, encounter order and first failure. |
| 5. Ordering, ranking and result ownership | At 100,000 rows complete nonindexed ordering and the short ranking window outperform the reference in both layouts, while the delta full scan is near parity. Consolidated analytical peak RSS has a higher observed median (37.312 MiB against 28.781 MiB before and 26.578 MiB for reference). Investigate this variability, broader ordering and ranking shapes and intermediate ownership while preserving the original comparison schedule and SQL work contract. |

Keep the fast published-owner COUNT, repeated exact queries, SQL loading
rate and bounded residency as explicit regression controls. Repeat the
observed warm delta point, read tail, consolidated single-DELETE and
analytical RSS regressions alongside the protected workload matrix. Preserve
the improved reopen and TEXT range as explicit controls. Use the actual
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

The narrow-row, TEXT and durable-I/O iteration passed all 113 Release
and 113 ASan/UBSan tests. All 35 distinct ThreadSanitizer inventory cases
passed across two selections with the shared format fixture repeated.
The final execution, ranking and group coordinate cases completed in
56.98, 44.48 and 46.16 s within the original timeouts. The deterministic
durable read overlap and first pre-arm synchronization fault controls
passed. All enabled native static-analysis targets passed with LLVM
23.1.7. The [current evidence](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/README.md)
retains the exact source identities, the final 40-observation smoke
control and the complete accepted matched performance measurements. The
protected host admission remains inconclusive on macOS build 26C62.

The compact-overlap iteration passed all 113 Release and 113 ASan/UBSan
tests. All 35 distinct ThreadSanitizer inventory cases passed across two
selections, with the format fixture repeated. The final execution, ranking
and group coordinate cases completed in 55.07, 44.48 and 47.02 s within
their original timeouts. The deterministic durable read overlap case
passed. All enabled native static-analysis targets passed with LLVM 23.1.7.
The [compact-overlap evidence](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-compact-overlap-2026-12-21/README.md)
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
