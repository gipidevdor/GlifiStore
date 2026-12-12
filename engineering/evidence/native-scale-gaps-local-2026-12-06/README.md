# Native scale gap follow-up

GFS-EVID-NATIVE-SCALE-GAPS-20261206 compares the published prior source
with the candidate on Apple M4 arm64.

- A checked monotone BIGINT primary key resolves two-sided SQL ranges
  before projection. An ordered window accounts for every admitted
  candidate and the exact native comparator work. A streaming window
  accounts for the same reached prefix, including a fulfilled FETCH.
- Derived reads can use the owning published catalog's order witness.
  A derived JOIN operand of up to one row block borrows its already owned
  result rows. The JOIN retains match order, the shared work charges
  and each projection outcome.
- Dense consolidated BIGINT columns reuse the existing ARM64 tagged
  decode kernel. The scalar continuation reports the first bad cell after
  key checks over the admitted prefix. A bounded tile carries exact bounds
  and modulo-64-bit sums.
- Large durable writes batch up to eight WAL frames or sixteen adjacent
  main pages. Their canonical bytes, sync count, WAL retirement and
  mirrored-root publication keep the existing contracts. The exact
  short-write and recovery outcomes are tested in the ordinary VFS.

## Historical matched end-to-end workloads

The full scale driver verifies exact counts and result digests for every
admitted query. The wide durable and consolidated fixtures use one
million rows and 30 columns split across 31 databases. Fresh open runs
in a new process with the filesystem cache in its session state.
The reference is admitted in the four delta fixtures. Durable time
includes the separately reported reference checkpoint.

| Workload | Unit | Prior | Candidate | Independent reference |
| --- | --- | ---: | ---: | ---: |
| Equijoin, independently checked derived inputs | µs | 735.292 | 15.500 | 17.542 |
| Wide ordered page | µs | 1,178.042 | 68.416 | 165.959 |
| Equijoin, in-memory wide | µs | 727.042 | 14.167 | 13.333 |
| Wide ordered page, in-memory wide | µs | 1,268.250 | 69.000 | 143.667 |
| Whole-workload peak RSS | MiB | 274.359 | 274.672 | 86.203 |
| Live heap after load and commit | MiB | 252.214 | 252.214 | 74.169 |
| Data and WAL extent | MiB | 258.547 | 258.547 | 90.035 |
| Insert throughput | rows/s | 411,054.262 | 410,346.280 | 321,582.219 |
| Durable commit and checkpoint | ms | 1,049.175 | 820.596 | 643.901 |
| Fresh-process open | ms | 125.287 | 123.879 | 11.523 |
| Fresh-process open peak RSS | MiB | 267.078 | 267.094 | 9.094 |
| Filtered SUM | ms | 14.649 | 14.301 | 44.795 |
| Grouped COUNT | ms | 49.155 | 48.041 | 149.012 |
| Point mutation and rollback | µs | 13.875 | 11.459 | 22.875 |

The consolidated fixture opened in 234.251 ms before and 129.417 ms
after. Its fresh-open peak moved from 259.188 to 259.188 MiB.
Complete-workload peak moved from 607.312 to 608.625 MiB.

## Focused controls

| Workload | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| Ordered range, dense 32,768 × 30 | µs | 432.604 | 47.500 |
| Ordered range, gaps | µs | 455.625 | 48.395 |
| Streaming range with early FETCH | µs | 194.270 | 6.542 |
| Descending order control | µs | 435.833 | 433.291 |
| Short ordered range control | µs | 1.730 | 1.083 |
| Consolidated decode 32,769 × 30 | ms | 4.488 | 0.874 |
| Consolidated decode 65,537 × 2 | ms | 0.677 | 0.274 |
| Consolidated late diagnostic | ms | 4.524 | 0.923 |
| Consolidated 63-row control | µs | 1.042 | 1.167 |
| Durable dense same-extent commit, 8 MiB + 13 bytes | ms | 26.952 | 23.382 |
| Durable single-page edit, 128 MiB + 13 bytes | ms | 25.676 | 24.876 |
| Durable small control | ms | 16.417 | 16.221 |

The range fixture compares every emitted cell outside timing and includes
ordered gaps, an early streaming FETCH, an exhausted OFFSET, descending
order and a short input. The decode fixture checks all cells, statistics,
exact re-encoding and the late diagnostic. The durable fixture clones a
common APFS base, switches each byte for the dense arm or changes one
partial page for the sparse arm, and checks generation, logical bytes and
canonical padding after reopen. The tested region includes the full
synchronization required by the commit API.

The 63-row decoder control moved from 1.042 to 1.167 µs. Its peak was
stable. The wide delta fixture retained the full decoded catalog, and
fresh-open latency, process RSS and file extent remain the largest gaps
against the reference. The in-memory equijoin remains close to the
reference at 14.167 versus 13.333 µs. The durable result covers the
observed native request batches and exact replay outcomes.

## Exact native replay

Export `e04541191f165ebdb00a293de659ca35b28d1847` twice, use the preceding campaign's
`SOURCE_SHA256SUMS` for the prior tree, and apply `scale-gaps.patch` only
in the candidate tree before checking this campaign's `SOURCE_SHA256SUMS`.
Build `glifistore_engine` using native CMake, Ninja, `CMAKE_BUILD_TYPE=Release`,
`BUILD_TESTING=OFF` and the pinned formatter. The verification profiles use
native Release, ASan/UBSan and ThreadSanitizer builds of the candidate.

Use the rationalized campaign's `probes/build-engine-probe.sh TREE BUILD PROBE_SOURCE OUTPUT_PROBE`
for the retained `primary_range_probe.cpp` and `dense_base_decode.cpp`.
Use the prior engine iteration's `build-sparse-commit.sh TREE BUILD OUTPUT_PROBE`
for its `sparse_commit.cpp`. Use the rationalized campaign's
`probes/build-scale-probe.sh TREE BUILD OUTPUT_PROBE` for the full scale
fixture, with `REFERENCE_PREFIX` set to the installation in the environment.

    python3 probes/run_primary_range.py PRIOR CANDIDATE OUT --pairs 7
    python3 ENGINE_ITERATION/run_catalog_decode.py PRIOR CANDIDATE OUT
    python3 ENGINE_ITERATION/run_sparse_commit.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 7
    python3 RATIONALIZED/probes/run_scale.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 3 --reference

Both process arms use the same fixtures, preparation boundaries and
checks for all workloads. Samples rotate or alternate execution order.
Tables report per-arm medians. CSVs additionally preserve per-pair ratios
where the driver supplies them.

[Preceding campaign](../native-rss-followup-local-2026-12-06/README.md) ·
[Scale sources](../native-rationalized-rss-local-2026-12-05/probes) ·
[Decode and durable drivers](../native-engine-iteration-local-2026-12-05/README.md) ·
[Candidate patch](scale-gaps.patch) · [Source digests](SOURCE_SHA256SUMS) ·
[Environment](environment.txt) · [Executable digests](https://github.com/gipidevdor/GlifiStore/blob/d330561b7e1254091ba50aa50a87fc7e8d8face6/engineering/evidence/native-scale-gaps-local-2026-12-06/executables.sha256)

- [Range samples](https://github.com/gipidevdor/GlifiStore/blob/d330561b7e1254091ba50aa50a87fc7e8d8face6/engineering/evidence/native-scale-gaps-local-2026-12-06/primary-range-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/d330561b7e1254091ba50aa50a87fc7e8d8face6/engineering/evidence/native-scale-gaps-local-2026-12-06/primary-range-summary.csv)
- [Decode samples](https://github.com/gipidevdor/GlifiStore/blob/d330561b7e1254091ba50aa50a87fc7e8d8face6/engineering/evidence/native-scale-gaps-local-2026-12-06/decode-raw.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/d330561b7e1254091ba50aa50a87fc7e8d8face6/engineering/evidence/native-scale-gaps-local-2026-12-06/decode-summary.csv)
- [Durable samples](https://github.com/gipidevdor/GlifiStore/blob/d330561b7e1254091ba50aa50a87fc7e8d8face6/engineering/evidence/native-scale-gaps-local-2026-12-06/sparse-commit-raw.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/d330561b7e1254091ba50aa50a87fc7e8d8face6/engineering/evidence/native-scale-gaps-local-2026-12-06/sparse-commit-summary.csv)
- [Scale samples](https://github.com/gipidevdor/GlifiStore/blob/d330561b7e1254091ba50aa50a87fc7e8d8face6/engineering/evidence/native-scale-gaps-local-2026-12-06/scale-raw.jsonl) · [All scale observations](https://github.com/gipidevdor/GlifiStore/blob/d330561b7e1254091ba50aa50a87fc7e8d8face6/engineering/evidence/native-scale-gaps-local-2026-12-06/scale-summary.csv)

## Verification

The final native source passed all 90 Release and all 90 ASan/UBSan
CTest entries, 13 ThreadSanitizer concurrency entries and the separate
competing writer fault check. The installed package consumer passed.
Tests exercise dense and gapped intervals, private and pinned readers,
short and oversized JOIN inputs, LATERAL ownership, competing decode
errors, precise file requests and recovery of exact generations after
partial frame and main-page batches.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)
