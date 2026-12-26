# V3 automatic small redo, checked sparse pair preparation and typed ranges

Evidence `GFS-EVID-NATIVE-V3-SPARSE-PAIR-TYPED-RANGE-20261223`.
The exact paired predecessor is the published checkpoint `189874f1e7c71f7783b82c4f9c540b000d3f7851`.
The [prior production manifest](prior-source-sha256.txt) lists 206 paths,
SHA-256 `86eb584f362e50c4515c1c225589b4af52970d489d2eab086289659bf08392ba`.
The [candidate manifest](candidate-source-sha256.txt) lists the same paths,
SHA-256 `297cc4a108455078b89fb259212ce25342cca2f5e17f910aa25864ab80859a8c`.
The [candidate verification manifest](candidate-verification-source-sha256.txt)
adds the complete native verification inventory (296 paths), SHA-256
`8251e2d4b6d7c934c99c31f1e3d1c87e83c5975a3ef51e09f29eeda60ea23eb4`.
The [source patch](candidate-source.patch.gz) applied to the checkpoint
reconstructs both inventories.
The [campaign-support patch](campaign-support-source.patch.gz) and its
[SHA-256 manifest](campaign-support-source-sha256.txt) separately reconstruct
the versioned benchmark validators and reporting support.

## Refinements

- [ADR 0103](../../../docs/adr/0103-v3-automatic-small-deferred-commit.md)
  and [bounded small redo selection](../../../docs/spec/models/v3-automatic-small-deferred-commit.md).
  The existing fresh deferred home and installed-prefix mechanisms are
  admitted automatically under their independent size, extent, credit,
  predecessor and recovery guards. The public selection preference is
  independent of automatic large COW, and explicit transport preferences
  retain their precedence. Prior checkpoint failure before the successor
  arm remains a definite, retryable outcome for the earlier acknowledged
  prefix. The logical full-frame quota, persisted encodings and existing
  barriers remain unchanged. Sparse point publication chooses a fresh RootSet at the actual completed frame count when the reserved physical tail and full logical allowance permit.
- [ADR 0104](../../../docs/adr/0104-v3-bounded-pair-preparation.md) and
  [bounded pair preparation](../../../docs/spec/models/v3-bounded-pair-preparation.md).
  A complete checked predecessor owner admits a single selected dense
  BIGINT pair mutation through bounded key and row paths, exact statement
  work and checked assignments. The one-row private overlay defers full
  reconstruction until an ordinary consumer requires it. Matching current
  owner admission can publish through the previously verified index path
  copies. Arbitrary pair histories and changed-table conflicts retain their
  ordinary validation.
- [Projected ordered SELECT](../../../docs/spec/models/v3-paged-ordered-and-aggregate-select.md)
  and [JOIN pipelines](../../../docs/spec/models/v3-paged-joins.md) reuse
  a checked typed selection across row records and projected raw column
  carriers. The exact epoch, descriptor, lane order, logical work and
  page/row/byte debit remain part of admission. Only the required typed
  selected cells are emitted, avoiding ownership conversions and widening
  an observed mask only with its exact proof. The broader JOIN scratch
  and cold owner admission remain separate optimization obligations.

## Rejected reader-admission experiment

A provisional availability-word reader-lane variant was compared with the
previous mutex-lane admission using 10,000 rows, 2,048 exact point results
per caller and five repetitions per shape. It improved some saturated
throughput profiles, including two lanes with eight callers, while the
sixteen-caller delta control lost throughput. The saturation P99 increased
substantially. With two lanes and sixteen delta callers, the paired throughput ratio was 0.863 and the median per-process P99 changed from 19.625 to 1,065.459 µs. The variant was removed before the final source freeze.
Its provisional timings are excluded from the accepted population, and
this iteration keeps the established reader-lane admission.

## Archive of retained measurements

The original 759 observations are archived in [Git revision `96df6ca639d4dd1dd84b3ba636d48eabe1f3564f`](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/results.md). The archive branch `codex/benchmark-archive-v3-generation-checkpoint-20261226` at `ba8b2b3008e06da142f4d29eda876a077d94acbc` contains this revision. Use `git show 96df6ca639d4dd1dd84b3ba636d48eabe1f3564f:engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/results.md` to read the complete archived report. The twelve registered raw and summary files have the same revision. The local reports, probe sources and correctness evidence are preserved.

## Measurement boundaries

The reference adapters explicitly request the native checkpoint where ordinary
publication previously completed that boundary implicitly. Individual durable
mutations retain their existing commit-plus-checkpoint sample, setup and
consolidation settle their previous durable home boundaries. Mixed concurrent
client service records the final checkpoint separately from its client-loop
wall interval, which is the denominator of the raw throughput and the scope
of its process counters. The derived complete throughput in the system
report divides the completed client operations by the sum of those two
intervals (`wall_ns + checkpoint_ns`). Acknowledgement samples and process
counters retain their own client-loop boundary. The fixtures, query inputs,
external reference settings and independent value oracles remain the same.
The dedicated small-checkpoint control separates acknowledgement from full
durable retirement and includes the final checkpoint in its measured total
and process-counter interval.

## Automatic small-checkpoint campaign

The [complete report](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/small-checkpoint-results.md) contains 144 accepted
observations and 48 profile/arm summaries. Three fresh-process repetitions
compare the exact prior ordinary default, candidate automatic default,
candidate forced immediate, both revisions' explicit deferred preferences
and the external reference. Setup establishes the requested native placement
before measurement. The mixed profile uses separate unary UPDATE, DELETE and
INSERT transactions with a point visibility read after each acknowledgement.
All arms verify every surviving row and cell after reopen. The retained
[raw measurements](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/small-checkpoint-raw.jsonl), [commands](small-checkpoint-commands.jsonl),
[binary identities](small-checkpoint-build-identity.json) and
[offline validator](small-checkpoint-validator.log) bind the final sources.

For 24 successive transactions, the following are medians of repetition-matched
candidate automatic default divided by prior ordinary default. Every total
includes explicit retirement.

| Rows | Initial placement | Ack sum | Commit plus checkpoint | Complete workload | Ack P50 | Ack P99 | Peak RSS |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10,000 | Delta | 0.494 | 0.522 | 0.541 | 0.358 | 1.080 | 1.003 |
| 10,000 | Consolidated | 0.478 | 0.518 | 0.533 | 0.358 | 1.031 | 0.984 |
| 100,000 | Delta | 0.470 | 0.500 | 0.596 | 0.355 | 1.119 | 1.006 |
| 100,000 | Consolidated | 0.555 | 0.591 | 0.702 | 0.353 | 1.196 | 1.003 |

For 24 observations per process, the nearest-rank acknowledgement P99 is the
maximum of that sample. The 100,000-row consolidated profile retains a tail
cost while improving the complete workload. Its median observed maximum is
58.462 ms versus 48.770 ms previously. The 100,000-row delta profile also
records a higher maximum, from 13.821 ms to 15.595 ms. Fresh-root placement grows the measured
main extent by approximately 0.36 MiB over 24 mutations. Attributed writes and
peak RSS remain comparable, with slightly lower measured writes across the
four sustained profiles. The paired complete commit/checkpoint ratios for the
single-update controls are 1.043 and 0.995 (delta and consolidated). The small
1,000-by-three bulk control has ratio 1.057, and the 10,000-by-30 ordinary
fallback has ratio 0.990 with zero retained WAL. Both bulk controls have
unchanged measured write volume. These are local results for the measured
admitted profiles and their controls.

The independent [process-loss witness](small-checkpoint-late-root-loss.log)
checks three automatic mixed mode-4 records (49,152 bytes), one automatic
fresh mode-4 record (81,920 bytes), and three explicit retained mode-1 records
(49,152 bytes). Each child is stopped and killed while retaining its open
owner. An immediate-mode reopen verifies the complete results and empty WAL.
The byte-bounded dispatch and armed native fault schedules are separate test
evidence. The process-loss witness and local timing campaign do not establish
physical power-loss qualification.

## Integrated native verification

The complete native source and verification inventories reconstruct from the
published predecessor and retained patch. Final Release and ASan/UBSan each
pass 131/131 integrated tests and their installed-package consumer. The final
coverage collection passes the same 131 tests and retains 148 raw profiles in
49 separate executable scopes. [Changed-code coverage review](checked-coverage-review.log)
identifies 13 changed production paths, 292 binary/file summaries, 448 mapped
changed-function records and 1,655 changed-region branch records with a zero
count direction. The owner-specific tables preserve these gaps. The broader
partial ordered projection fallback and an unused internal append planner
entry have no recorded entry hit. The latter delegates the planner exercised
by the active publication tests. No global coverage or MC/DC conclusion follows.

ThreadSanitizer passes all 51 integrated cases, including exact pair publication,
snapshot, structural and group schedules. The updated concurrency benchmark was
linked before its integrated cases executed, and the nine comparison cases plus
the native format fixture pass a separate final rerun. All enabled native
static analysis targets pass; the final incremental invocation confirms the
mandatory scoped C++23 check of 230 native files. The initial analysis and race
wrapper logs retain the shell suffix failure caused by editing the evidence-only
reproduction script while the shell was executing. The native build and test
completions precede that suffix, and the final static and benchmark race reruns
exit successfully. No source was changed by the wrapper correction.

The [bounded fuzz profiles](checked-fuzz-summary.md) complete 10,515 executions
(10,000 SQL frontend, 515 paged file) without sanitizer diagnostics or failure
artifacts. The paged profile uses the six retained canonical pair/redo controls.
The [benchmark contract smoke](benchmark-contract-native-smoke.log) confirms
exact recovery with 32,768 retained aligned bytes for both layouts at 1,000
and 10,000 rows, ordinary reopen retirement, and the unchanged combined native
scale timing phase. The versioned validator rejects mismatched arm, phase and
WAL extent conditions. A non-timed 40-observation system smoke verifies all
eight workload families and 986 summary statistics. Its timing samples are
excluded from the accepted population.

The [protected performance admission](protected-performance.log) is
inconclusive because the available host build 26C91 differs from the pinned
26B131 configuration. Physical power-loss qualification and independent
assurance remain open. The local native observations establish the measured
workload boundaries on this Apple M4 host.

## Checked sparse compound mutation preparation

The [reopen profile](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-results.md) and [retained-checkpoint profile](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-retained-checkpoint-results.md)
contain 72 accepted observations, three matched triplets at 1,000, 10,000,
100,000 and 1,000,000 rows for each boundary. Independent validation replays
both 36-observation populations against the exact source and link inventories.
Each native fixture has a nonnullable three-BIGINT row schema with the
compound primary key `(b,a)`. Every resulting cell and ordered key is
verified, including disjoint bounded result windows at one million rows.
The native regression additionally checks internal stable RowIds and pinned
predecessor cells.

At one million rows with an already verified predecessor, key-changing
UPDATE preparation drops from 695.740 ms to 107.083 µs (paired ratio
0.0001540), and DELETE preparation from 705.544 ms to 107.250 µs (0.0001526).
The reference medians are 20.625 and 22.916 µs. The separate durable UPDATE
and checkpoint interval improves from 21.472 to 14.512 ms, and DELETE from
16.842 to 11.905 ms, versus 11.020 and 10.949 ms for the reference. The
separate rolled-back exact-miss preparation establishes the checkpoint
capability in 480.781 ms versus 1,184.294 ms previously. Cold first UPDATE
preparation still includes complete verification (1,248.257→478.467 ms).
Subsequent DELETE preparation on that owner takes 114.084 µs versus
745.257 ms. The cold first missing-key SELECT remains 61.764 ms versus
5.708 µs for the reference, with repeated misses at 2.041 versus 5.125 µs.

The retained-checkpoint million-row process writes fall from 377.012 to
219.711 MiB (paired ratio 0.583), with peak RSS steady at 14.422 MiB against
9.531 MiB reference. Final main extent is 84.063 MiB versus 84.047 MiB
previously, including one additional fresh root page, and 29.387 MiB for
the reference. The optimization removes relation-sized private reconstruction
from the admitted single-mutation preparation. Cold complete pair verification,
general typed compound histories and narrower stale/group validation remain
open.

## Typed projected ranges and JOINs

The [projected dense ranges campaign](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/join-pipeline-results.md) verifies
180 accepted observations with 84 reproducible summary rows. Each observed
query checks every ordered emitted BIGINT pair. At 100,000 rows the warm
delta narrow ordered projection takes 20.625 µs versus 6.218167 ms previously
(paired ratio 0.003328), and 16.292 µs for the reference. Peak RSS changes
from 6.813 to 6.938 MiB. The same consolidated query is already warm at
44.708 µs against 44.500 µs previously. Its first call improves from
10.745 to 9.077 ms (paired ratio 0.845). The consolidated two-lane JOIN
first call improves from 10.512 to 9.391 ms (paired ratio 0.910), with the
reference at 97.334 µs. Broad warm JOIN is 83.281/90.567 ms in delta and
consolidated versus 30.398 ms for the reference, with peak RSS
18.484/18.734 MiB versus 20.422. The 1,000-row delta direct ordered cold control increases 21.0% by paired
ratio, and the full narrow delta warm controls increase 9.4%, 12.3% and
4.8% at 1,000, 10,000 and 100,000 rows. The larger cold verification and
broad materialization costs remain for the next structural operator
refinement.


## Ordinary system matrix

The [complete report](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/results.md) and independent [offline validator](paired-system-validator.log)
retain 355 observations across all 25 ordinary system profiles, with 3,386
paired statistics reproduced. Each five-arm profile compares both native
placements against their exact prior owner and the external reference.

At 10,000 rows and eight mixed clients, checkpoint-inclusive write throughput
improves from 86.12 to 166.17/s in delta and 82.10 to 171.24/s in consolidated
(paired throughput ratios 2.081 and 2.077). The reference reaches 232.62/s.
Write P95 changes from 14.828 to 16.021 ms and 13.873 to 16.151 ms,
versus 6.082 ms. Eight read-only clients reach 449,817/363,577 operations/s,
versus 362,251. The previously qualified reader admission remains active.

The million-row thirty-column ordinary load is 355,265/353,375 rows/s
(delta/consolidated), versus 309,890. Commit plus checkpoint measures
532.926/514.523 ms against 113.309 ms. Prior values are 518.692/527.910 ms.
Peak RSS is 15.078/15.656 MiB against 11.969, and main extent
129.812/240.516 MiB against 89.723. Reopen is 0.297/0.372 ms against 1.006,
and repeated point lookup 2.292/2.750 µs against 22.000. Complete durable
load reaches 298,813/299,009 rows/s against 299,378 before separate
consolidation. The scope distinguishes SQL loading, durable publication,
physical consolidation and read execution.


The 1-GiB consolidated single pair in the ordinary matrix shows 4.835→7.701 s
for complete load despite nearly identical attributed bytes. The separately
retained [four alternating diagnostic pairs](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/large-diagnostic-results.md)
verify eight additional observations and produce a 0.997 median paired
complete-load ratio (range 0.794–1.079). The initial slowdown does not recur
systematically. The diagnostic remains separate from the 355-observation
matrix. These campaigns retain 759 accepted native observations in total.

[Reproduction commands](reproduction-measurements.sh) · [Native verification profiles](reproduction-quality.sh).
