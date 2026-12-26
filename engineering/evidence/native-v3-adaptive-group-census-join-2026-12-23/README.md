# V3 adaptive group admission, checked census and broad projected JOINs

Evidence `GFS-EVID-NATIVE-V3-ADAPTIVE-GROUP-CENSUS-JOIN-20261223`.
The preceding qualified source was still in the working tree at the start of
this iteration. Its exact production, verification and campaign support
inventories were verified in detached local baseline `a00e9bf1a457d1ee2ce8d5dc2cc8bd76780cc82c`
with tree `2ee85eefdd18faa03d6f9758be007c6c2da32c85`, based on published
`189874f1e7c71f7783b82c4f9c540b000d3f7851`. The main branch was not advanced
for the qualification. The preceding [native source patch](../native-v3-sparse-pair-typed-range-2026-12-23/candidate-source.patch.gz)
and [campaign support patch](../native-v3-sparse-pair-typed-range-2026-12-23/campaign-support-source.patch.gz)
reconstruct the measured preceding native and support source inventories from
the published parent. The exact local commit metadata is retained in
[prior-local-commit.txt](prior-local-commit.txt). Its local qualification reference
`refs/glifistore/qualification/a00e9bf1a457d1ee2ce8d5dc2cc8bd76780cc82c`
retains the exact detached tree for replay. The [prior production](prior-source-sha256.txt),
[verification](prior-verification-source-sha256.txt) and
[support](prior-campaign-support-source-sha256.txt) manifests bind that baseline.
The preceding production manifest SHA-256 is `297cc4a108455078b89fb259212ce25342cca2f5e17f910aa25864ab80859a8c`.
The [candidate production](candidate-source-sha256.txt) manifest lists the same 206 paths,
SHA-256 `f1f7b5b0ccaff973bc458acdda2ec828328689e54597be949cbe8123133c1f53`.
The [verification manifest](candidate-verification-source-sha256.txt) lists 296 paths,
SHA-256 `7b7d891dfe690699568449bd4a21fa82a843629e6af00bc781f1fb41414c75b1`.
The [candidate native patch](candidate-source.patch.gz) applied to the preceding exact native inventory reconstructs the measured candidate.
An analysis-only test correction subsequently inlines the identical broad JOIN
query string in its test lambda, eliminating a constant-folded local that the
static analyzer diagnosed as a dead store. The [final verification patch](final-verification.patch.gz)
and [final verification manifest](final-verification-source-sha256.txt) bind that
one test file correction (SHA-256 `5664aa6a273bed01c1ee4542bb305441874cbdc37b2be4809ea6b278d320648a`).
The production manifest and measured probe/archive identities are unchanged;
the final native verification reruns cover the corrected test inventory.

## Archive of retained measurements

The original 887 observations are archived in [Git revision `0bc7d66e3e0ce38bf74ebaa8e69a25807858180d`](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/results.md). The archive branch `codex/benchmark-archive-v3-generation-checkpoint-20261226` at `ba8b2b3008e06da142f4d29eda876a077d94acbc` contains this revision. Use `git show 0bc7d66e3e0ce38bf74ebaa8e69a25807858180d:engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/results.md` to read the complete archived report. The seventeen registered raw and summary files have the same revision. The local reports, validation probes and correctness evidence are preserved.

## Refinements under qualification

- [Adaptive group admission](../../../docs/spec/models/v3-automatic-group-admission.md)
  selects the established bounded group writer through a fixed participant hint.
- [Checked catalog census reuse](../../../docs/spec/models/v3-catalog-census-reuse.md)
  retains exact same-leaf successor proofs and checks fixed BIGINT pair carriers.
- [Projected JOIN ownership](../../../docs/spec/models/v3-paged-joins.md)
  transfers one completed broad projected owner and preserves ordinary work charges.
- [Dense row reachability](../../../docs/spec/models/v3-dense-row-reachability.md)
  reuses checked immutable row-page proofs across compatible descriptor changes.

## Adaptive bounded group admission

[Complete campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/adaptive-group-results.md) · [Paired ratios](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/adaptive-group-ratios.csv) · [Raw observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/adaptive-group-raw.jsonl) · [Binary identity](adaptive-group-build-identity.json).

The 240 accepted observations cover 10k and 100k rows, 1, 2, 4 and 8
simultaneous writers, with and without independent membership edits. Each
of the sixteen shapes has three paired repetitions in five arms (exact prior
ordinary default, candidate automatic default, candidate individual opt-out,
candidate explicit group and external reference). The native owner is
configured with one worker; concurrent clients synchronously stage disjoint
three-hit/three-absence UPDATE and DELETE intervals and explicitly checkpoint
after their 32 mutations. Complete exact cells and reopen are checked outside
the measured interval. Independent replay validates every command, population
and statistic.

| Rows | Writers | Scenario | Prior writes/s | Candidate automatic | Candidate individual | Reference |
| ---: | ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | 1 | Steady | 188.8 | 182.4 | 187.6 | 251.1 |
| 10,000 | 2 | Steady | 168.8 | 303.0 | 170.5 | 253.2 |
| 10,000 | 4 | Steady | 165.3 | 495.0 | 174.4 | 230.5 |
| 10,000 | 8 | Steady | 164.5 | 899.5 | 164.5 | 241.6 |
| 10,000 | 8 | Independent membership edits | 126.2 | 335.0 | 130.4 | 192.3 |
| 100,000 | 1 | Steady | 160.6 | 170.9 | 174.8 | 251.5 |
| 100,000 | 2 | Steady | 149.9 | 268.1 | 159.9 | 254.2 |
| 100,000 | 4 | Steady | 144.1 | 449.8 | 157.0 | 261.1 |
| 100,000 | 8 | Steady | 151.6 | 603.5 | 162.3 | 235.5 |
| 100,000 | 8 | Independent membership edits | 118.5 | 276.2 | 126.9 | 202.8 |

All eligible automatic eight-client waves produce four main mutation
generations for 32 edits and zero conflicts, preserving exact membership.
The paired total throughput ratios versus the prior are 5.766 and 2.707 at
10k and 3.982 and 2.331 at 100k (steady and stale). Paired commit P99 ratios
are 0.108/0.168 at 10k and 0.350/0.379 at 100k. The 100k eight-client
steady and stale RSS measurements are 14.95/15.22 MiB. Single-writer steady
same-source automatic/individual ratios are 0.984/0.978, and stale ratios
1.002/0.946. The 100k stale single-writer P99 increases 18.6% against the
previous default. The count is only a prospective hint; an idle staged
candidate can cause the existing bounded collection interval. These control
costs remain recorded. The measured concurrent gains justify default
admission in this bounded domain; general group histories remain open.

## Broad projected JOIN ownership

[Complete campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/join-pipeline-results.md) verifies 180 observations and
84 exact summary rows over three row scales, four query shapes and both native
placements. Broad 100,000-row warm query latency falls from 83.103 to 45.246
ms in delta and 91.369 to 50.529 ms in consolidated (paired ratios 0.546 and
0.554), versus 30.430 ms for the reference. Cold broad latencies fall from
89.482 to 48.083 and 90.703 to 53.904 ms. Attributed writes over eight calls
fall from 105.313 to 49.094 MiB in both layouts. Peak RSS falls from
18.516/18.719 to 17.984/18.328 MiB against 20.391. At 1,000 rows the broad
warm delta median is 275.5 µs, versus 305.5 µs for the reference, with zero
attributed scratch writes in both native layouts. Narrow controls retain their
previous typed and checked range paths, including a small delta warm increase
at 1k. The broad range transfers the completed private operand once; remaining
JOIN stage output, sorting and cold independent owner verification stay in the
ordinary checked pipeline.

## Checked cold compound census

The [reopen profile](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-results.md) and [retained-checkpoint control](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-results.md)
verify 72 accepted observations through one million rows. The prior and
candidate use the byte-identical retained probe with independent full-cell
and reopen oracles. A checked consecutive key in the same immutable primary
leaf can reuse the verified descent, charging the ordinary path work. The
admitted complete fixed BIGINT carrier avoids constructing all row values
during the independent checkpoint census.

At one million rows the cold first UPDATE preparation falls from 475.179 to
72.782 ms (paired ratio 0.1532, about 6.53×), and the explicitly rolled-back
checkpoint admission from 474.388 to 70.922 ms (0.1495). At 100k rows the
cold first UPDATE falls from 40.956 to 7.179 ms (0.1736), and checkpoint
admission 41.275 to 7.355 ms. The already verified 1M UPDATE preparation
remains about 97 µs, versus 105 µs previously, and DELETE 109 versus 103 µs.
Cold first missing-pair SELECT still takes approximately 57.5 ms, versus
60.3 ms before. An unproved absence continues its checked authoritative row
traversal. The native reference comparison remains 5.7 µs for that first miss.
The 1M retained-checkpoint peak RSS is 14.375 MiB against 14.344, and
attributed writes remain 219.711 MiB. The retained million-row DELETE durable
control increases from 11.733 to 12.857 ms (paired ratio 1.153), while
its UPDATE durable control decreases from 15.989 to 15.739 ms. The 1k cold
load increases 6.9% by paired ratio, and the 10k/100k subsequent DELETE
preparation controls increase 12.3%/16.2% (3/11 µs absolute). The same full exact verification and
original logical page budget remain independently checked. New tests include
full budget boundaries, signed/tied keys, inversion, wrong same-leaf RowId,
malformed tagged payloads, and pinned earlier and reopened roots.

## Immutable dense row-page maintenance

The [primary reclamation campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-results.md) verifies
24 observations across four table sizes and three alternating exact-source
pairs. Each seed is copied byte-for-byte, the same-table point mutation and
its pinned older reader are checked, and every cell is verified after reopen.
Every accepted arm selects exactly 255, 2 and 72 credits respectively across
its cold, changed-table and disjoint-table maintenance phases. The canonical
final main-file bytes match across each pair and the final sidecar is empty.
The existing fault-enabled exact read witness measures 66→18 main reads for
an unchanged table, 72→55 after changing the retained table and 77→28 on a
subsequent whole-table proof replay, including the nested cached page visits.

| Rows × 30 | Cold prior (ms) | Cold candidate | Same-table prior (ms) | Same-table candidate | Disjoint prior (ms) | Disjoint candidate |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 128 | 17.995 | 23.416 | 12.617 | 12.860 | 14.545 | 14.868 |
| 10,000 | 25.419 | 21.447 | 15.926 | 13.034 | 13.532 | 13.615 |
| 100,000 | 59.536 | 28.839 | 47.638 | 13.921 | 14.718 | 13.739 |
| 999,999 | 399.392 | 101.761 | 375.237 | 44.783 | 14.589 | 12.653 |

Every phase includes its explicit durable checkpoint. At 999,999 × 30 the
paired cold and changed-table latency ratios are 0.255 and 0.119, and CPU
ratios 0.214 and 0.094. Their peak RSS changes 10.36→11.75 MiB and
11.73→13.16 MiB, consistent with the bounded retained row-page proof store.
The primary 128-row cold control increases 31.0% by paired ratio, while its
ordinary write extent remains identical. The additional four alternating
128-row diagnostic pairs give a 1.124 median paired cold ratio (range
0.828–1.181) and CPU ratio 1.049, with identical attributable writes. The
initial magnitude does not recur in the diagnostic population. The small
cold median cost and the resident proof size remain explicit controls. The
checked maintenance cache does not introduce a durable retirement ledger;
persisted generation-ordered retirement remains a separate obligation.

## Ordinary system matrix

The [complete paired results](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/results.md) combine 887 accepted native observations, including the 355-observation ordinary system matrix across 25 profiles and the 524 dedicated observations above. Eight additional alternating 1-GiB diagnostic observations are retained separately in the [large-data diagnostic report](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/large-diagnostic-results.md).
The ordinary matrix retains the original admission and independent exact reference oracle. [Raw observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/paired-raw.jsonl.gz) · [Paired summary](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/paired-summary.csv) · [Environment and source identity](environment.json) · [Commands](commands.jsonl).

| Workload and boundary | Prior | Candidate | Reference |
| --- | ---: | ---: | ---: |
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

- **Delta**. The million-row SQL load measures 352,527.071→352,873.975 rows/s (paired ratio 1.007, reference 311,406.113 rows/s); commit plus checkpoint measures 548.887→543.141 ms (paired ratio 0.990, reference 114.117 ms). Eight read-only clients measure 446,049.662→440,999.139 operations/s (paired ratio 1.004, reference 357,448.294 operations/s), while the eight-client mixed profile measures 181.216→195.835 mutations/s (paired ratio 1.028, reference 251.922 mutations/s), with write P95 15.077→14.997 ms (paired ratio 0.995, reference 4.158 ms). The partitioned 1-GiB complete load measures 4.507→4.559 s (paired ratio 1.012, reference 6.623 s).
- **Consolidated**. The million-row SQL load measures 355,434.176→349,578.000 rows/s (paired ratio 0.982, reference 311,406.113 rows/s); commit plus checkpoint measures 526.374→526.581 ms (paired ratio 1.000, reference 114.117 ms). Eight read-only clients measure 361,008.285→366,125.654 operations/s (paired ratio 1.003, reference 357,448.294 operations/s), while the eight-client mixed profile measures 185.606→183.549 mutations/s (paired ratio 0.950, reference 251.922 mutations/s), with write P95 15.062→15.889 ms (paired ratio 1.006, reference 4.158 ms). The partitioned 1-GiB complete load measures 5.369→7.949 s (paired ratio 1.481, reference 6.623 s).

The single consolidated 1-GiB pair shows 5.369→7.949 s for complete load with almost identical attributed writes. Four alternating diagnostic pairs give a paired median of 0.995 (range 0.638–1.006) and identical median attributed writes of 4,496.750 MiB. The initial result remains recorded. The slowdown does not recur systematically in the diagnostic population.

The ordinary delta grouped JOIN control regresses at every scale. The 1k median changes 125.584→166.250 µs (paired ratio 1.324), 10k 2.647→3.054 ms (1.155), and 100k 20.279→24.105 ms (1.189, range 1.152–1.210) versus 23.534 ms for the reference. The 100k consolidated median is 22.259 ms versus 22.128 before. At 100k the complete delta analytical profile has identical attributed writes and a paired user CPU ratio of 1.058. The base-table grouped JOIN is distinct from the derived broad JOIN transfer. The cause of the recurring delta regression remains open. Ordinary mixed read P99 rises 333.125→363.625 µs in delta and 458.542→519.541 in consolidated (paired ratios 1.099/1.133). The 1k missing TEXT point P99 changes 2.791→6.250 µs and 2.417→5.583 µs, versus 7.958 µs for the reference. The full report preserves all other controls.

The full report records the distinct measured boundaries of load, commit and checkpoint, consolidation, query execution, process telemetry and explicit recovery. The dedicated bounded writer, compound, JOIN and reclamation observations retain their separate populations. The protected host gate requires macOS build 26B131; the recorded host uses 26C91.

## Final native correctness and static checks

The final corrected test inventory passes all 131 integrated tests in Release,
ASan/UBSan and the native coverage profile. Both installed-package consumers
pass again. The enabled native static-analysis targets pass after the test-only
constant correction described above, with pinned native formatting and the
scoped C++23 policy passing. The original analyzer diagnostic and subsequent
successful build are retained separately. The [bounded fuzz profiles](checked-fuzz-summary.md)
complete 10,481 executions without failure artifacts (10,000 SQL and 481 paged).

[Release](release-correction-tests.log) · [ASan/UBSan](asan-correction-tests.log) ·
[Coverage archive](coverage-reports.tar.gz) · [Coverage review](checked-coverage-residual-review.md) ·
[Static analysis](analyze-final.log.gz) · [Reproduction](reproduction-quality.sh).

ThreadSanitizer's initial integrated run passes 50 of 51 cases with a 60-second timeout in the group-coordinate case while other verification jobs are active. All sixteen affected engine cases pass on the corrected test inventory. The isolated CTest rerun passes the format fixture and the group-coordinate case within 46.88 seconds under its original timeout. The initial timeout, exact corrected reruns and isolated result are retained. No race diagnostic is reported.

[Initial race run](tsan-initial.log.gz) · [Corrected engine cases](tsan-correction-tests.log) · [Isolated case](tsan-isolated-group.log).

The 148 native coverage profiles yield 49 distinct executable reports. The
changed-source review retains 202 file maps, 580 function mappings and 1,277
zero-direction branch records across nine changed production paths. Unexecuted
defensive directions, feasible schedules, exhaustive coverage and MC/DC remain
open. The protected performance gate reports a host mismatch (26C91 versus
required 26B131). Physical-media durability qualification remains open.
