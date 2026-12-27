# Native RSS and execution algorithms

GFS-EVID-NATIVE-RSS-ALGORITHMS-20261206 compares the exact published
prior source with the candidate on Apple M4 arm64.

- Large packed row directories give nearby BIGINT blocks a bounded native
  mapping owner. A mapping is reclaimed once its final owning reference
  is gone. A pinned generation keeps every borrowed block valid.
  Ordinary allocations and individual copy-on-write blocks retain their
  small owner shape. The catalog layout and persisted format stay stable.
- An eligible GROUP BY retains the first member and cardinality per group.
  It uses the same charged comparisons and ordering as the ordinary
  membership tree. The reference route covers other expressions and
  unqualified standard library configurations.
- The writer inserts canonical BIGINT tags with the ARM64 vector kernel.
  Explicit little-endian writes cover partial tiles and other targets.
- Dense WAL batches submit bounded vectors of headers, borrowed images and
  padding. The ordinary fully synchronized commit and replay use their
  established byte stream and matching failure boundaries.

## Matched end-to-end workloads

The wide durable and consolidated fixtures use one million rows and 30
columns split across 31 databases. The driver validates every supported
result digest and the reopen witness. The independent reference runs the
four admissible delta fixtures with the same results. Its durable time
includes its separate checkpoint.

| Workload | Unit | Prior | Candidate | Independent reference |
| --- | --- | ---: | ---: | ---: |
| Whole-workload peak RSS | MiB | 274.297 | 272.250 | 86.703 |
| Fresh-process open | ms | 123.184 | 119.430 | 11.456 |
| Fresh-process open peak RSS | MiB | 267.125 | 266.531 | 9.188 |
| Data and WAL extent | MiB | 258.547 | 258.547 | 90.035 |
| Insert throughput | rows/s | 409,681.393 | 410,238.268 | 322,944.587 |
| Durable commit and checkpoint | ms | 802.248 | 757.498 | 616.798 |
| Grouped COUNT | ms | 47.452 | 41.220 | 148.704 |
| Filtered SUM | ms | 13.907 | 17.008 | 43.977 |
| Equijoin with derived keys | µs | 16.125 | 13.083 | 19.542 |
| Wide ordered page | µs | 66.375 | 65.792 | 164.416 |
| Point mutation and rollback | µs | 13.291 | 12.500 | 23.083 |

The consolidated workload peak moved from 611.922 to 369.625 MiB.
Resident RSS after consolidation moved from 508.594 to 275.719 MiB.
Consolidation time moved from 910.072 to 834.601 ms.
Fresh-process opening of the consolidated files moved from 125.090
to 126.779 ms.

Allocator live counters only account for malloc-managed memory. Packed
row mappings remain part of the measured process RSS and must be included
through that measurement. The process opens the same data in a new
process with the filesystem cache in its session state.

## Focused controls

| Workload | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| Resident RSS after replacing wide packed rows | MiB | 382.594 | 192.953 |
| Peak RSS, wide packed rows and their replacement | MiB | 382.594 | 208.766 |
| Peak RSS with the predecessor pinned | MiB | 67.938 | 67.875 |
| Peak RSS, packed narrow control | MiB | 30.141 | 30.156 |
| Grouped COUNT, 100,000 distinct groups and a short output window | ms | 15.666 | 10.802 |
| Grouped COUNT, wide 32,768 × 30 | ms | 0.743 | 0.627 |
| Peak RSS, many groups and a short output window | MiB | 15.062 | 13.516 |
| Catalog encode, 32,768 × 30 | ms | 2.456 | 0.993 |
| Catalog encode, 65,536 × 2 | ms | 0.515 | 0.234 |
| Catalog encode, retry of stale extent hint | ms | 5.759 | 2.643 |
| Catalog encode, 8 × 2 control | µs | 0.833 | 0.833 |
| Durable dense same-extent commit, 8 MiB + 13 bytes | ms | 22.183 | 22.514 |
| Durable single-page edit, 128 MiB + 13 bytes | ms | 20.313 | 21.446 |
| Durable small control | ms | 15.447 | 15.317 |

The packed ownership probe checks every row before releasing the raw
owner. Its pinned control retains the old owner while constructing the
replacement. The grouping probe checks all output rows with independent
exact counts and digests, including short output after many groups. The
encoder probe checks every canonical cell, the exact encoded extent and
decoded rows. Durable observations clone an identical native fixture and
verify every main-file byte and generation after independent reopen.

The native compiler stack report attributes 132,112 bytes to the previous
`commit_pages` frame and 17,648 bytes to the candidate. The vectored Darwin
callee adds 448 bytes in the admitted build. These figures describe frames
compiled with `-fstack-usage`. Process RSS is measured separately.
The SDK's native I/O vector capacity is 1,024 entries on the measured host.

The isolated wide append median moved from 37.727 to 39.477 ms for
786,432 rows, and the narrow control moved from 4.037 to 4.193 ms.
The normalized durable load throughput remained close to the prior arm.
The raw dense commit moved from 22.183 to 22.514 ms and the single-page
control moved from 20.313 to 21.446 ms. There is a separate full-workload
filtered SUM cost on the wide durable delta, with a median of 17.008 ms
compared with 13.907 ms on the prior build. The independent reference's
median on that SUM was 43.977 ms. Fresh ordinary SQL open still retains
its decoded data and the current storage extent does not shrink.

## Exact native replay

Export revision `9c31e70675f80cfbd38c2335b6e5917bf82d9bcc` twice and verify the preceding campaign's
`SOURCE_SHA256SUMS` in the prior tree. Apply `rss-algorithms.patch` in the
candidate only and verify this campaign's `SOURCE_SHA256SUMS`. Configure
native Release using CMake, Ninja, `BUILD_TESTING=OFF` and the pinned
formatter. Build `glifistore_engine` in each tree. The integrated test
profiles compile the same candidate source with testing enabled.

Use the rationalized campaign's `probes/build-engine-probe.sh TREE BUILD PROBE_SOURCE OUTPUT_PROBE`
for the packed ownership, group-count and catalog encoding probes. Use its
`probes/build-scale-probe.sh TREE BUILD OUTPUT_PROBE` for the six scale
workloads. Set `REFERENCE_PREFIX` to the installation in the technical
environment record. Use the earlier engine iteration's
`build-sparse-commit.sh TREE BUILD OUTPUT_PROBE` for its durable probe.
    python3 probes/run_packed_backing.py PRIOR CANDIDATE OUT --pairs 7
    python3 probes/run_group_count.py PRIOR CANDIDATE OUT --pairs 5
    python3 probes/run_catalog_encode.py PRIOR CANDIDATE OUT
    python3 ENGINE_ITERATION/run_sparse_commit.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 7
    python3 RATIONALIZED/probes/run_scale.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 3 --reference

For the stack witness, add `-fstack-usage` to the native Release compile
of `src/storage/snapshot_file.cpp` in each tree with includes for `src`
and `include`. The observed relevant entries are retained with the
compiler version and the native vector limit.

Each driver alternates or rotates the arm order in fresh processes.
The tables report per-arm medians from the accepted observations.

[Preceding campaign](../native-scale-gaps-local-2026-12-06/README.md) ·
[Scale build and fixture](../native-rationalized-rss-local-2026-12-05/probes) ·
[Durable fixture](../native-engine-iteration-local-2026-12-05/README.md) ·
[Source patch](rss-algorithms.patch) · [Source digests](SOURCE_SHA256SUMS) ·
[Native environment](environment.txt) · [Executable digests](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/executables.sha256) ·
[Stack report](wal-stack.txt)

- [Packed backing samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/packed-backing-raw.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/packed-backing-summary.csv)
- [Group count samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/group-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/group-summary.csv)
- [Catalog encoding samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/encode-raw.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/encode-summary.csv)
- [Durable samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/sparse-commit-raw.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/sparse-commit-summary.csv)
- [Scale samples](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/scale-raw.jsonl) · [All scale observations](https://github.com/gipidevdor/GlifiStore/blob/7e32b54bc63594e65008616d718f71e152fbe53c/engineering/evidence/native-rss-algorithms-local-2026-12-06/scale-summary.csv)

## Verification

The final native source passed 90 Release and 90 ASan/UBSan CTest
entries, 13 ThreadSanitizer concurrency entries and the separate competing
writer fault check. The installed package consumer also passed. The full
catalog test executable passed with the codec object compiled using
`-U__ARM_NEON` on the same host.
Additional witnesses cover allocation cuts at the first mapped append,
pinned old generations, exact grouping comparison pairs, unaligned codec
tiles and scalar tails, and prefixes inside a WAL header, image and padding.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log) · [Scalar codec](scalar-catalog-tests.log)
