# Rationalized native RSS and engine work

GFS-EVID-NATIVE-RATIONALIZE-20261205 pairs the preceding published
source with four refinements on Apple M4 arm64.

- Eligible ordinary SQL owners release the checked serialized image
  after synchronous decoding. First use of that image by a serialized
  operation reloads and verifies it before arming the WAL.
- Admitted BIGINT NOT NULL JOIN output uses packed signed cells.
  Other intermediate layouts use checked ordinary row storage.
- A staged boxed UPDATE copies only the needed cells of a shared block
  when it would otherwise duplicate owning TEXT cells immediately replaced.
- Consolidation jobs borrow visible packed runs and respect their
  row, range and deletion boundaries.

## Focused comparisons

| Workload | Prior | Candidate | Median paired change |
| --- | ---: | ---: | ---: |
| Keyed JOIN, 99,840 outputs × 10 columns | 48.125 MiB | 23.641 MiB | -50.9% |
| Keyed JOIN, 99,840 outputs × 10 columns | 91.750 ms | 58.773 ms | -36.0% |
| CROSS JOIN, 92,160 outputs × 10 columns | 36.375 MiB | 13.781 MiB | -62.1% |
| CROSS JOIN, 92,160 outputs × 10 columns | 27.457 ms | 4.031 ms | -84.9% |
| TEXT UPDATE stage, additional peak above open | 49.656 MiB | 0.391 MiB | -99.2% |
| TEXT UPDATE stage, 64 replaced 768 KiB cells | 7.013 ms | 0.130 ms | -98.1% |
| SQL reopen for reads, 12 wide files, resident RSS | 158.125 MiB | 87.016 MiB | -45.0% |
| SQL reopen for reads, 12 wide files, peak RSS | 158.125 MiB | 87.016 MiB | -45.0% |
| First point commit after reopening the wide files | 16.568 ms | 17.948 ms | +6.6% |
| Second point commit after reopening the wide files | 14.031 ms | 13.993 ms | -0.1% |
| Consolidation of 1,000,000 keys with a pinned reader | 5.188 ms | 4.837 ms | -8.1% |
| Consolidation, 100,000 rows × 16 | 12.821 ms | 10.837 ms | -15.5% |
| Parallel range consolidation with deletion gaps | 0.196 ms | 0.137 ms | -30.3% |

## Wide durable scale

One million rows and 30 columns across 31 databases on the same host.
The table reports process medians. The storage extent includes the
main file and WAL after commit. Fresh-open measures open in a new
process with the filesystem cache in its session state.

| Workload | Unit | Prior | Candidate | Independent reference |
| --- | --- | ---: | ---: | ---: |
| Whole workload peak RSS | MiB | 522.438 | 520.344 | 86.641 |
| Live heap after load and commit | MiB | 507.214 | 507.215 | 74.169 |
| Main data and WAL | MiB | 258.547 | 258.547 | 90.035 |
| Insert throughput | rows/s | 412,341.937 | 414,228.601 | 321,879.389 |
| Durable commit and checkpoint | ms | 1,075.197 | 1,070.585 | 632.082 |
| Fresh-process open time | ms | 131.971 | 121.187 | 11.532 |
| Fresh-process open RSS | MiB | 514.047 | 267.172 | 9.188 |
| Fresh-process peak at open | MiB | 514.047 | 267.172 | 9.188 |
| Point UPDATE and rollback | µs | 13.208 | 11.209 | 25.667 |
| COUNT | ms | 0.009 | 0.010 | 10.880 |
| Filtered SUM | ms | 14.023 | 13.934 | 43.687 |
| Grouped COUNT | ms | 46.782 | 46.697 | 149.187 |
| Point SELECT | µs | 1.458 | 1.709 | 19.583 |
| Wide ordered page | ms | 1.096 | 1.111 | 0.165 |
| Equijoin | ms | 0.728 | 0.726 | 0.017 |

The focused memory reductions apply at their measured ownership
boundaries. The wide durable scale also has an earlier insertion peak
while newly built databases still hold their resident cache.

### Historical measurement files

- [Join samples](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/join-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/join-summary.csv)
- [Point UPDATE samples](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/point-text-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/point-text-summary.csv)
- [Reopen and commit samples](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/deferred-reopen-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/deferred-reopen-summary.csv)
- [Consolidation samples](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/base-key-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/base-key-summary.csv)
- [Scale samples](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/scale-raw.jsonl) · [All scale cases and parameters](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/scale-summary.csv)

## Native verification

The final source passed 90 CTest entries in Release and 90 in ASan/UBSan.
ThreadSanitizer passed 13 concurrency entries and the competing writer
fault check. The installed package consumer also passed.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)

## Paired replay

Export the exact prior revision 8e9876b819e60b21d14537159aee1fff9e85f60c
twice. Verify PRIOR_SOURCE_SHA256SUMS in the prior tree. Apply
rationalize.patch only to the candidate tree and verify SOURCE_SHA256SUMS
there. Configure native Release builds with CMake, Ninja, BUILD_TESTING=OFF
and the pinned formatter. Build glifistore_engine in both.

Use probes/build-engine-probe.sh TREE BUILD PROBE_SOURCE OUTPUT_PROBE
with packed_join_probe.cpp, point_text.cpp, deferred_reopen.cpp and
base_key_rss.cpp. For probes/build-scale-probe.sh TREE BUILD OUTPUT_PROBE,
set REFERENCE_PREFIX to the dependency installation in the technical
environment record.

    python3 probes/run_packed_join.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIR --pairs 7
    python3 probes/run_point_text_rss.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIR --scratch SCRATCH --pairs 5
    python3 probes/run_deferred_reopen.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIR --scratch SCRATCH --pairs 7
    python3 probes/run_base_key_rss.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIR --scratch SCRATCH --pairs 5
    python3 probes/run_scale.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIR --scratch SCRATCH --pairs 3 --reference

The drivers use fresh processes and rotate or alternate arm order. Each
benchmark has exact value or canonical byte oracles. The join fixture
checks both independent sums and cardinality. The TEXT mutation fixture
checks new values, unchanged neighbors, pinned predecessors and rollback
outside the stage timer. Its peak growth isolates the extra high-water
memory after snapshot open. The deferred reopen fixture measures ordinary
SQL open, subsequent point reads and two consecutive independent persisted
point commits. Its file clones make each arm start from identical contents.
The consolidation fixture checks every projected tail cell, count and sum,
including parallel split jobs over a fragmented delta.

The matrices report native Apple M4 Release observations. RSS includes the
process and its live owners. Current RSS, peak RSS and allocator-reported
heap live bytes have separate columns. The scale suite includes six workload
shapes, exact counts and digests for every supported query, bulk insertion,
rollback, storage footprint and fresh process reopening. The million-row
wide cases span 31 files. Reference observations use the same result
oracles. Durable timings include each engine's checked completion boundary,
including the separately reported reference checkpoint. The filesystem
retains its session cache across measured fresh processes.

Historical executable fingerprints remain in the original revision.

[Base Key](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/base-key-executables.sha256) · [Deferred Reopen](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/deferred-reopen-executables.sha256) · [Join](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/join-executables.sha256) · [Point Text](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/point-text-executables.sha256) · [Scale](https://github.com/gipidevdor/GlifiStore/blob/e04541191f165ebdb00a293de659ca35b28d1847/engineering/evidence/native-rationalized-rss-local-2026-12-05/scale-executables.sha256)
