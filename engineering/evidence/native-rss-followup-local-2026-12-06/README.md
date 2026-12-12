# Native RSS and execution follow-up

GFS-EVID-NATIVE-RSS-FOLLOWUP-20261206 compares the exact preceding local
candidate with four refinements on Apple M4 arm64.

- Ordinary SQL releases large encoded checkpoints after complete commit.
  Later whole writes validate prior bytes and find dirty pages in the
  same 256 KiB VFS scan. Fixed and same-extent page writers restore and
  retain the checked payload for warm writes.
- An eligible terminal `COUNT(*)` consumes the matched JOIN cardinality.
  The engine also admits a condition-free packed Cartesian count from its
  checked product, with the original statement work charges.
- When rebuilding consolidated rows, boxed UPDATE skips old values already
  replaced by evaluated assignments. Untouched cells and pinned readers
  retain their previous semantics.
- The lexer reserves a bounded suffix of token storage when a large owner
  fills. Full tokens keep direct borrowed views and the existing diagnostics.

## Focused native comparisons

| Workload | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| Front end | ms | 1.640 | 1.616 |
| Front end peak RSS | MiB | 11.156 | 9.359 |
| Late syntax rejection peak RSS | MiB | 11.203 | 9.406 |
| Short SELECT parse | µs | 0.655 | 0.671 |
| Keyed JOIN, 99,840 outputs × 10 columns | ms | 57.934 | 54.205 |
| Keyed JOIN peak RSS | MiB | 23.547 | 15.188 |
| Cartesian COUNT, 92,160 combinations | µs | 3,488.458 | 5.125 |
| Cartesian COUNT peak RSS | MiB | 13.672 | 5.875 |
| Boxed UPDATE stage, 48 MiB of replaced TEXT | ms | 7.161 | 0.161 |
| Boxed UPDATE peak growth above open | MiB | 49.656 | 0.453 |
| Boxed UPDATE retaining the 48 MiB TEXT | ms | 6.947 | 7.040 |
| Online durable load, 8 × 20,001 rows × 30 columns, process RSS | MiB | 88.234 | 52.000 |
| Online durable load peak RSS | MiB | 88.234 | 52.000 |
| Sparse whole write after the online load | ms | 18.449 | 19.153 |
| Dense whole write after the online load | ms | 20.882 | 21.698 |
| First point commit after a whole write | ms | 15.881 | 16.915 |
| Warm point commit after a whole write | ms | 16.003 | 15.981 |

The JOIN fixture uses one worker and checks an independently calculated
cardinality for each timed query. The boxed UPDATE witness verifies all
cells, the adjacent row, its pinned predecessor and exact rollback. It
samples peak growth above the opened fixture and includes an equal-sized
case that retains its TEXT. The front-end probe checks every parameter
ordinal in an 8,000-row INSERT and the exact diagnostic for an otherwise
identical statement with a rejected suffix. It observes peak RSS through
the first parse and times repetitions separately. The short SELECT
controls for ordinary token growth.

## Durable scale

One million rows and 30 columns across 31 databases on the same host.
Storage extent includes the main file and WAL after commit. Fresh-process
open uses the filesystem cache in its session state. The independent
reference executes the same result oracles. Its durable time includes
its checkpoint.

| Workload | Unit | Prior | Candidate | Independent reference |
| --- | --- | ---: | ---: | ---: |
| Whole workload peak RSS | MiB | 520.266 | 275.531 | 86.406 |
| Live heap after load and commit | MiB | 507.215 | 252.215 | 74.177 |
| Main file and WAL | MiB | 258.547 | 258.547 | 90.035 |
| Insert throughput | rows/s | 413,060.654 | 414,565.740 | 322,615.287 |
| Durable commit and checkpoint | ms | 1,045.868 | 1,019.798 | 642.626 |
| Fresh-process open time | ms | 121.680 | 121.782 | 11.584 |
| Fresh-process peak at open | MiB | 267.109 | 267.141 | 9.016 |
| Point UPDATE and rollback | µs | 14.209 | 12.500 | 22.709 |

The matching consolidated fixture fell from 861.609 to 613.062 MiB in
whole-workload peak RSS. Its consolidation phase moved from 935.198
to 964.198 ms. In the online cache fixture, the bounded predecessor
read added 0.705 ms to the median sparse whole write and 1.034 ms to
the first point commit after a large whole write. The following
point commit used the restored cache. Fresh-process open still
allocates the decoded catalog and its single-file decode scratch.

The selected paths remove allocations, character buffer copies or pair
traversals. The streamed preparation retains the existing native checksum
implementation and WAL frame selection. These measurements qualify the
listed workloads and compilation target.

## Historical observations

- [Parser samples](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/frontend-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/frontend-summary.csv)
- [JOIN samples](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/count-join-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/count-join-summary.csv)
- [UPDATE samples](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/base-text-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/base-text-summary.csv)
- [Online cache samples](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/online-cache-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/online-cache-summary.csv)
- [Scale samples](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/scale-raw.jsonl) · [All scale cases and parameters](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/scale-summary.csv)

## Exact native replay

Export revision `8e9876b819e60b21d14537159aee1fff9e85f60c` twice and
apply `rationalize.patch` from the preceding campaign in both trees.
Verify that campaign's `SOURCE_SHA256SUMS` in the prior tree. Apply
`followup.patch` only to the candidate tree. Verify this campaign's
`SOURCE_SHA256SUMS` there. Build `glifistore_engine` in each tree using
native CMake, Ninja, `CMAKE_BUILD_TYPE=Release`, `BUILD_TESTING=OFF` and
the pinned formatter. The native verification also builds the same
candidate with testing enabled. The native Release engine and lexer flags
match across arms.

Use the preceding campaign's `probes/build-engine-probe.sh TREE BUILD PROBE_SOURCE OUTPUT_PROBE`
for `frontend_peak.cpp`, `count_join_probe.cpp`, `base_text.cpp` and
`online_cache.cpp`. Use its `probes/build-scale-probe.sh TREE BUILD OUTPUT_PROBE`
for the scale arm with `REFERENCE_PREFIX` set to the installation recorded
in the environment. The build, probe and schema sources remain available
through the preceding rationalization evidence.

    python3 probes/run_frontend_peak.py PRIOR CANDIDATE OUT --pairs 7
    python3 probes/run_count_join.py PRIOR CANDIDATE OUT --pairs 7
    python3 probes/run_base_text_rss.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 5
    python3 probes/run_online_cache.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 5
    python3 PRIOR_CAMPAIGN/probes/run_scale.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 3 --reference

Each driver alternates or rotates native Release observations in fresh
processes. Times and RSS in the tables are per-arm medians. Durability
observations include the API's synchronization obligations. Each online
cache observation verifies the complete canonical bytes and generation
on reopen after sparse and dense whole writes, growth, shrink and two
point writes. The scale driver checks exact counts and digests for every
admitted query. Only final matched observations are retained.

[Preceding campaign and sources](../native-rationalized-rss-local-2026-12-05/README.md) ·
[Follow-up patch](followup.patch) · [Source digests](SOURCE_SHA256SUMS) ·
[Native environment](environment.txt) · [Executable digests](https://github.com/gipidevdor/GlifiStore/blob/9c31e70675f80cfbd38c2335b6e5917bf82d9bcc/engineering/evidence/native-rss-followup-local-2026-12-06/executables.sha256)

## Verification

The final native source passed all 90 Release and all 90 ASan/UBSan
CTest entries. ThreadSanitizer passed 13 concurrency entries and the
separate competing writer fault check. The installed package consumer
passed. The new fault witness rejects a corrupted deferred predecessor
before arming the WAL and verifies exact persisted values after retry.
The query and mutation witnesses exercise work limits, first diagnostic
and snapshot ownership. The lexer witness checks malformed and sparse
suffixes and the exact token limit.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)
