# Native filtered SUM, reopen and compact page plans

GFS-EVID-NATIVE-SUM-REOPEN-20261206 compares the published prior source
with the candidate on Apple M4 arm64.

- A single eligible filtered BIGINT SUM borrows a packed row run or two
  dense base columns, charges the full proven predicate work and folds
  each matching value in its original order. It retains a checked count
  of work and an exact signed prefix with no member-ordinal vector.
  Checked base summaries can resolve proven complete and empty ranges.
- The catalog decoder settles the strictly increasing BIGINT key prefix
  with local state. The first repeated or inverted key resumes the prior
  key check. A malformed cell later in a tile retains the established
  diagnostic order.
- The WAL and main-file writers carry checked 16-bit page ordinals in
  their private plans. Parallel comparison partitions bit markers by
  whole bytes. External page IDs, canonical bytes, the full checksum and
  all synchronization and recovery boundaries keep their existing contract.

## Matched end-to-end workloads

The wide fixtures use one million rows and 30 columns split across 31
files. The scale driver verifies exact values and result digests for every
admitted query. Fresh-open measures a new process with the filesystem
cache in its session state. The independent reference runs the same
oracles for the four delta fixtures. Durable time includes its checkpoint.

| Workload | Unit | Prior | Candidate | Independent reference |
| --- | --- | ---: | ---: | ---: |
| Filtered SUM on wide durable delta | ms | 15.511 | 13.232 | 43.849 |
| Filtered SUM on wide in-memory delta | ms | 14.928 | 13.266 | 32.820 |
| Filtered SUM on wide durable consolidated | ms | 104.899 | 1.030 | — |
| Whole-workload peak RSS on durable delta | MiB | 272.266 | 271.609 | 86.469 |
| Whole-workload peak RSS on consolidated | MiB | 367.281 | 371.719 | — |
| Fresh-process open | ms | 118.501 | 115.566 | 11.189 |
| Fresh-process open peak RSS | MiB | 266.562 | 266.578 | 9.031 |
| Data and WAL extent | MiB | 258.547 | 258.547 | 90.035 |
| Insert throughput | rows/s | 408,222.826 | 407,581.007 | 321,691.876 |
| Durable commit and checkpoint | ms | 750.747 | 771.099 | 633.668 |
| Grouped COUNT | ms | 27.843 | 41.083 | 148.264 |
| Equijoin with derived keys | µs | 15.083 | 14.042 | 17.250 |
| Wide ordered page | µs | 67.458 | 71.666 | 158.833 |
| Point mutation and rollback | µs | 9.000 | 12.666 | 22.042 |

Resident RSS after consolidation moved from 275.766 to 275.672 MiB.
Fresh-process opening of the consolidated files moved from 124.406
to 123.793 ms.

## Focused controls

| Workload | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| Filtered wide file delta | µs | 215.917 | 58.625 |
| Filtered wide file delta, sparse matches | µs | 63.459 | 44.959 |
| Filtered dense file base | µs | 3,507.750 | 32.916 |
| Filtered dense base, all rows prove selected | µs | 3,492.584 | 0.458 |
| Short filtered SUM control | µs | 0.959 | 0.500 |
| Expression fallback control | µs | 214.417 | 212.083 |
| Decode, 32,768 × 30 | ms | 1.339 | 1.250 |
| Decode, 65,536 × 2 | µs | 271.458 | 117.416 |
| Decode, malformed tail | ms | 1.637 | 1.571 |
| Short decoder control | µs | 1.417 | 1.500 |
| Durable dense same-extent commit, 8 MiB + 13 bytes | ms | 23.697 | 23.448 |
| Durable single-page edit, 128 MiB + 13 bytes | ms | 26.493 | 25.547 |
| Durable small control | ms | 16.636 | 16.290 |

The filtered SUM fixture checks exact scalar values in wide memory and
file rows, partial and complete dense ranges, sparse matches, a short
input and a general expression. Decoder samples check exact output and
re-encoding or the first malformed-input diagnostic. The durable probe
clones a checked native fixture for sparse, dense and short commits and
verifies generation, complete bytes and canonical padding on reopen.

The logical page plan element shrank from eight bytes to two. At the
20,480-page bound the logical entries occupy 40 KiB. Marker space is
2,560 bytes. In the native `-fstack-usage` build, the `commit_snapshot`
frame moved from 21,024 to 3,120 bytes. Replay's frame size stayed
66,480 bytes. These figures describe compiler stack frames and private
metadata. Process peak RSS is measured independently.

The first three-pair matrix showed a change in wide durable grouped COUNT
and checkpoint time. Five additional pairs on that fixture alone showed
41.118 → 41.032 ms for grouped COUNT and 757.116 → 759.745 ms for commit
and checkpoint. Filtered SUM in that repeat moved from 15.512 to 13.185 ms.
The original scale observations and the entire repeat are retained.

The short decoder control moved from 1.417 to 1.500 µs. Full-process RSS
in the wide durable delta stayed near 272 MiB. The ordinary SQL file
still decodes its owned data at open; both open latency and file extent
remain above the measured reference. The consolidated peak in this
three-pair run moved from 367.281 to 371.719 MiB.

## Exact native replay

Export `d330561b7e1254091ba50aa50a87fc7e8d8face6` twice and verify the preceding campaign's
`SOURCE_SHA256SUMS` in the prior tree. Apply `native-followup.patch` only
in the candidate tree and verify this campaign's `SOURCE_SHA256SUMS`.
Build `glifistore_engine` using native CMake, Ninja, `CMAKE_BUILD_TYPE=Release`,
`BUILD_TESTING=OFF` and the pinned formatter.

Use the rationalized campaign's `probes/build-engine-probe.sh TREE BUILD PROBE_SOURCE OUTPUT_PROBE`
for the retained `filtered_sum_probe.cpp` and the earlier engine iteration's
`catalog_decode.cpp`. The same earlier directory supplies
`build-sparse-commit.sh TREE BUILD OUTPUT_PROBE` and the durable probe source.
Build the scale fixture with the rationalized campaign's
`probes/build-scale-probe.sh TREE BUILD OUTPUT_PROBE` and set `REFERENCE_PREFIX`
to the installation recorded in the environment.

    python3 probes/run_filtered_sum.py PRIOR CANDIDATE OUT --pairs 5
    python3 ENGINE_ITERATION/run_catalog_decode.py PRIOR CANDIDATE OUT
    python3 ENGINE_ITERATION/run_sparse_commit.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 7
    python3 RATIONALIZED/probes/run_scale.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 3 --reference
    python3 RATIONALIZED/probes/run_scale.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 5 --workload delta_durable

For the stack witness, add `-fstack-usage` to the native Release compile
of `src/storage/snapshot_file.cpp` with the tree's `include` and `src`
paths. The comparison tables report per-arm medians from final matched
observations. Drivers alternate or rotate fresh-process observations.

[Preceding campaign](../native-rss-algorithms-local-2026-12-06/README.md) ·
[Scale fixture and build source](../native-rationalized-rss-local-2026-12-05/probes) ·
[Decode and durable drivers](../native-engine-iteration-local-2026-12-05/README.md) ·
[Candidate patch](native-followup.patch) · [Source digests](SOURCE_SHA256SUMS) ·
[Environment](environment.txt) · [Executable digests](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/executables.sha256) ·
[Stack report](storage-stack.txt)

- [Filtered SUM samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/sum-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/sum-summary.csv)
- [Decode samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/decode-raw.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/decode-summary.csv)
- [Durable samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/sparse-commit-raw.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/sparse-commit-summary.csv)
- [Scale samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/scale-raw.jsonl) · [All scale observations](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/scale-summary.csv)
- [Isolated durable repeat samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/durable-repeat-raw.jsonl) · [Repeat summary](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-sum-reopen-local-2026-12-06/durable-repeat-summary.csv)

## Verification

The final native source passed 90 Release and 90 ASan/UBSan CTest
entries, 13 ThreadSanitizer concurrency entries and the separate competing
writer fault check. The installed package consumer also passed. The full
catalog tests passed with the codec object compiled using `-U__ARM_NEON`.
New witnesses exercise ordered overflow, exactly exhausted group work,
consolidated and pinned readers, a duplicate key before a malformed tag,
wide public and WAL page indices with valid low bits and changed pages on
both sides of a parallel marker boundary.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log) · [Scalar codec](scalar-catalog-tests.log)
