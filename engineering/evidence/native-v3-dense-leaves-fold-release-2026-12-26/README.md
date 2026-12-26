# Checked dense index leaves, grouped JOIN folding, composite misses and space release

607 accepted observations on Apple M4, 16 GiB, native arm64 Release, macOS build 26C91. [Complete results](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/results.md) · [Host](build-host.json) · [Checksums](SHA256SUMS).

At one million rows and 30 columns, three trials per arm with default placement show a reduction in the median commit through checkpoint from 574.31 to 415.85 ms. The median paired ratio is 0.690. The complete load moves from 3460.35 to 3242.95 ms, against 3470.56 ms for the reference. The reference spends 150.32 ms in the durable boundary and peaks at 9.73 MiB against 14.08 MiB for the candidate. The process counters still attribute 368.62 MiB to the native commit. The resulting database has a 178.42 MiB main file. The forced ordinary control takes 487.04 ms and writes 547.19 MiB. The full result and reopen checks include every cell. The CPU profile motivates avoiding a second traversal of private records. The same candidate also contains three other changes, so attribution beyond the admitted workloads requires separate isolation.

At 100,000 rows the dedicated grouped JOIN takes 21.159 → 18.230 ms in delta and 23.339 → 20.726 ms after consolidation. All four paired ratios are below one for both layouts. The first unproved composite miss after reopening one million rows takes 63.627 → 47.688 ms versus 0.00575 ms for the reference. Subsequent misses take 1.834 µs versus 5.000 µs, while UPDATE preparation still takes 79.804 ms. UPDATE acknowledgement regresses from 14.923 to 16.847 ms. A retained checkpoint costs 80.104 ms before a 0.116 ms UPDATE preparation. All three profiles retain complete post-mutation result checks.

Explicit maintenance released 161.078 MiB from 325.969 MiB on the 999,999-row fixture in 154.719 ms, with 6.266 MiB process peak RSS. The full 1 GiB consolidated load took 5344 → 5167 ms in one pair. No diagnostic repeat was triggered. The independent 1M scale run shows lower commit-plus-checkpoint time for both layouts. Delta SQL ingestion slowed from 352,655 to 338,606 rows/s. Eight mixed clients completed 200.598 → 182.096 writes/s in delta versus 251.517 for the reference. Consolidated read P99 under mixed load grew from 0.446 to 0.491 ms versus 0.139 ms. At 10,000 rows consolidated text UPDATE commit through checkpoint rose from 12.821 to 13.170 ms. Readers, tails and text operations share host effects. Individual values are local observations with limited replication.

## Archive of retained measurements

The original 607 observations are archived in [Git revision `ba8b2b3008e06da142f4d29eda876a077d94acbc`](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/results.md). The archive branch `codex/benchmark-archive-v3-generation-checkpoint-20261226` at `ba8b2b3008e06da142f4d29eda876a077d94acbc` contains this revision. Use `git show ba8b2b3008e06da142f4d29eda876a077d94acbc:engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/results.md` to read the complete archived report. All fourteen registered raw and summary files share the same revision. The local reports, validation probes and correctness evidence are preserved.

## Boundaries and controls

| Metric · layout | Prior | Candidate | SQL reference |
|---|---:|---:|---:|
| SQL rows/s · delta | 352655.033 | 338606.361 | 312337.808 |
| SQL rows/s · consolidated | 344963.986 | 352735.946 | 312337.808 |
| Commit + checkpoint (ms) · delta | 559.596 | 359.284 | 116.066 |
| Commit + checkpoint (ms) · consolidated | 556.669 | 349.111 | 116.066 |
| Durable rows/s · delta | 293827.028 | 301880.808 | 301451.413 |
| Durable rows/s · consolidated | 289249.109 | 312266.894 | 301451.413 |
| Reopen (ms) · delta | 0.378 | 0.393 | 1.041 |
| Reopen (ms) · consolidated | 0.383 | 0.374 | 1.041 |
| Warm point (µs) · delta | 2.500 | 2.250 | 20.792 |
| Warm point (µs) · consolidated | 2.333 | 2.334 | 20.792 |
| Peak RSS (MiB) · delta | 15.188 | 15.156 | 11.859 |
| Peak RSS (MiB) · consolidated | 15.750 | 15.719 | 11.859 |
| Main file (MiB) · delta | 129.812 | 129.812 | 89.723 |
| Main file (MiB) · consolidated | 240.516 | 240.516 | 89.723 |
| Grouped JOIN (ms) · delta | 20.296 | 17.824 | 23.557 |
| Grouped JOIN (ms) · consolidated | 22.955 | 20.042 | 23.557 |
| 8 readers (ops/s) · delta | 449463.749 | 448254.511 | 360391.560 |
| 8 readers (ops/s) · consolidated | 355622.420 | 363262.781 | 360391.560 |
| Mixed writes/s · delta | 200.598 | 182.096 | 251.517 |
| Mixed writes/s · consolidated | 178.163 | 178.197 | 251.517 |
| Mixed read P99 (ms) · delta | 0.366 | 0.353 | 0.139 |
| Mixed read P99 (ms) · consolidated | 0.446 | 0.491 | 0.139 |
| Mixed write P95 (ms) · delta | 14.990 | 15.069 | 4.062 |
| Mixed write P95 (ms) · consolidated | 15.088 | 14.912 | 4.062 |
| 1 GiB load (ms) · delta | 6614.658 | 4589.578 | 6684.791 |
| 1 GiB load (ms) · consolidated | 5344.001 | 5167.174 | 6684.791 |
| Bulk load ms | 2886.010 | 2826.408 | 3319.680 |
| Bulk ack ms | 574.274 | 415.830 | 10.528 |
| Bulk checkpoint ms | 0.001 | 0.001 | 139.434 |
| Bulk durable ms | 574.307 | 415.855 | 150.318 |
| Bulk total ms | 3460.348 | 3242.947 | 3470.563 |
| Bulk peak rss mib | 14.125 | 14.078 | 9.734 |
| Bulk commit write mib | 368.617 | 368.617 | 123.469 |
| pair-canonical first miss ms | 64.070 | 47.630 | 0.006 |
| pair-canonical later miss us | 1.917 | 1.792 | 5.041 |
| pair-canonical update prepare ms | 80.383 | 79.749 | 0.025 |
| pair-canonical delete prepare ms | 0.132 | 0.125 | 0.021 |
| pair-retained-checkpoint checkpoint warmup ms | 80.355 | 80.104 | 0.013 |
| pair-retained-checkpoint first miss ms | 64.325 | 47.332 | 0.006 |
| pair-retained-checkpoint later miss us | 1.958 | 1.917 | 5.000 |
| pair-retained-checkpoint update prepare ms | 0.114 | 0.116 | 0.021 |
| pair-retained-checkpoint delete prepare ms | 0.128 | 0.107 | 0.018 |
| pair first miss ms | 63.627 | 47.688 | 0.006 |
| pair later miss us | 2.000 | 1.834 | 5.000 |
| pair update prepare ms | 80.540 | 79.804 | 0.026 |
| pair delete prepare ms | 0.123 | 0.119 | 0.020 |

The system matrix uses 1,000,000 × 30 for scale, 100,000 rows for analytics and 10,000 rows for concurrent trials with eight readers. The mixed workload uses eight clients. System medians and the independent single-writer bulk medians come from separate runs. Each column reports the median of the named arm. The summaries also report the median of matched ratios where applicable. Independent medians need not add or divide exactly.

- [Bulk consumption](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/bulk-consumption-results.md)
- [Grouped join](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/grouped-join-results.md)
- [Pair canonical](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-canonical-results.md)
- [Pair](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-results.md)
- [Pair retained checkpoint](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-retained-checkpoint-results.md)
- [Sparse release](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/sparse-release-results.md)

- [System matrix](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/paired-summary.csv) covers scaling, analytical controls, mutations, text, read scaling, mixed access, recovery and large inputs. The 1 GiB observation has one pair per layout. Process-level reopening leaves OS cache state uncontrolled.
- [Dense replacement](../../../docs/adr/0107-v3-checked-dense-index-leaves.md) uses the complete private row witness on the admitted signed integer sequence to emit identical leaf entries. The ordinal callback and failure order remain observable. Commit barriers and redo policy are unchanged. The bounded staging control, forced ordinary and copy-on-write controls measure different placement costs.
- [Terminal grouped JOIN](../../../docs/spec/models/v3-paged-joins.md) preserves the logical pair budget, first representative and signed intermediate error order. Six cases use four alternating pairs each. Peak RSS covers all analytical controls in the same process.
- [Unproved absence](../../../docs/spec/models/v3-pair-index-refinement.md) still requires complete authoritative validation after reopen. A prior miss or checkpoint can move that cost outside mutation preparation. See the [admission analysis](cold-pair-qualification.md).
- [Space maintenance](../../../docs/adr/0108-v3-unreachable-space-release.md) requires a checkpointed file and exclusive admission. Both durable roots and their protected allocation state constrain the released runs. The older engine performs an idle checkpoint control. Allocation comes from filesystem blocks, while the submitted page count may include existing holes. The logical extent is unchanged. The probe checks pinned-reader refusal and reopened contents. Partial physical progress is retryable under a fresh census. Persisted retirement and automatic compaction remain open.

## Verification and limits

Release, ASan/UBSan and coverage each passed 131/131. The installed consumer passed. ThreadSanitizer passed 51/51 concurrency cases. Native analyze completed across enabled targets. The pinned formatter checked 230 paths. [Bounded fuzzing](checked-fuzz-summary.md) completed 10,598 runs. [Coverage review](checked-coverage-residual-review.md) identifies uncovered outcomes and scope limits. The initial coverage fixture required the explicit formatter path. A shell driver failure after the first integrated run prompted a fresh complete Release run. The [host gate](protected-performance.log) is inconclusive on this OS build. Physical power loss, all I/O schedules and universal performance remain unqualified.

## Native reconstruction and replay

The local Git reference `refs/glifistore/qualification/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f` retains the exact prior revision, stored in this clone. The two measured worktrees share that HEAD. The candidate adds [the patch](candidate-source.patch.gz). The [reconstruction inventory](native-reconstruction.log) records the fallback from published base `189874f1e7c71f7783b82c4f9c540b000d3f7851` through the two December 23 campaigns in order, including their support and final verification patches. Check the inventories after each patch. Exact changed-line coverage replay requires the recorded prior Git object. Paths in recorded commands refer to the original scratch directory.

- Production manifest SHA-256, prior `f1f7b5b0ccaff973bc458acdda2ec828328689e54597be949cbe8123133c1f53`, candidate `b2c47858800001c14113baaeab484471267455723078d84a5657310186d4fb89`. Both include 206 files. Verification inventories include 296 files each. Five support sources are checked separately.
- The [archived commit body](prior-local-commit.txt) reproduces the exact local object identifier with git hash-object -t commit. The tree and parent must also be available for Git-based verification.
- Supply an empty private scratch directory as `$iteration` and this absolute directory as `$evidence`. Create detached Git worktrees named prior and candidate at the prior revision. Apply the decompressed candidate patch with git apply in the candidate. Use [quality commands](reproduction-quality.sh) from the product checkout for release, analyze, asan, tsan, coverage and fuzz. Use the same Release configure and build lines for prior with its own source and prior-build directory. The [coverage commands](checked-coverage-reproduction.txt) require remapping the original scratch paths.
- Run `bash "$evidence/reproduction-measurements.sh" "$iteration" prepare` and then the run and verify actions separately. Run the build and quality steps from the checkout containing this evidence. Keep native verification and other measurements idle while running. The [monitor](monitor-measurement.py) sampled matching processes every two seconds. Sampling can miss shorter events.
- For independent offline replay from the candidate, use [the retained verification log](retained-verification.log) and the campaign runners with this directory as output. The original acquisition checked prior identity in the live detached worktree. The SHA inventory covers the retained files except itself.

The monitor recorded 444 samples. All 144 matching samples belonged to the two measured build directories. The other 300 samples were empty. The small delta grouped JOIN at 1,000 rows includes a paired ratio of 1.245.

Raw populations: bulk-consumption 72, grouped-join 48, pair-canonical 36, pair 36, pair-retained-checkpoint 36, paired 355, sparse-release 24. The protected gate, setup controls, CPU sample and smoke results contribute zero observations.

## Prior Release commands

From the prior worktree, use the same measured native options.

```bash
sed -n -e '/^args=(/p' -e '/cmake --preset release /p' "$e/reproduction-quality.sh" |
  sed 's@candidate-build@prior-build@g' > "$iteration/prior-configure.sh"
source "$iteration/prior-configure.sh"
cmake --build "$iteration/prior-build" --parallel 5 --target all glifistore_reference_scale
```

## Independent replay

From the exact candidate tree, set the absolute evidence path in `$e` first. These commands verify the retained outcomes without rewriting generated results.

```bash
python3 -B engineering/paired_system_campaign.py verify "$e"
python3 -B "$e/grouped-join-campaign.py" verify --output "$e"
python3 -B "$e/bulk-consumption-campaign.py" verify "$e"
python3 -B "$e/sparse-release-campaign.py" verify "$e"
bash "$e/cold-pair-reproduction.sh" "$e" "$e" verify-retained
```
