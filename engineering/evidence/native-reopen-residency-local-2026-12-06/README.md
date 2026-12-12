# Native dense column residency, grouping and boxed decoding

GFS-EVID-NATIVE-REOPEN-RESIDENCY-20261206 compares the published prior
source with the candidate on Apple M4 arm64.

- Large dense BIGINT columns own individually releasable anonymous Darwin
  extents. A shared column stays live through the last snapshot owner.
  Small columns retain ordinary allocation. The codecs still take the
  same span of initialized signed cells.
- Unfiltered native grouping visits each live packed row run in encounter
  order. Eligible cardinality-only queries can reuse the comparison charge
  and node of an earlier lookup while the private tree generation matches.
  The cache has sixteen slots and the ordinary map serves larger groups,
  cache collisions and other shapes.
- The boxed decoder writes complete BIGINT values and admitted NULLs directly
  into their owning cells for all-BIGINT schemas. It applies the ordinary
  scalar reader to a different tag or incomplete value at the same cursor.
  Key admission still precedes the following cell.

## Matched end-to-end workloads

The wide fixtures use one million rows and 30 columns split across 31
files. The scale driver verifies exact values and result digests for every
admitted query. Fresh-open measures a new process with the filesystem
cache in its session state. The independent SQL reference runs the same
oracles for the four delta fixtures. Compare durable time using the row
that includes checkpoint in both engines.

| Workload | Unit | Prior | Candidate | Independent reference |
| --- | --- | ---: | ---: | ---: |
| Wide consolidated full peak RSS | MiB | 371.578 | 283.297 | — |
| Wide consolidated RSS after close | MiB | 272.828 | 32.906 | — |
| Wide consolidated RSS after the final close | MiB | 371.578 | 34.109 | — |
| Wide consolidation | ms | 849.629 | 849.718 | — |
| Wide consolidated reopen in the same process | ms | 111.962 | 116.551 | — |
| Wide consolidated reopen in a fresh process | ms | 126.608 | 125.065 | — |
| Narrow consolidated reopen in the same process | ms | 1.194 | 1.505 | — |
| Grouped COUNT on the wide consolidated fixture | ms | 8.963 | 3.159 | — |
| Grouped COUNT on the wide durable delta | ms | 40.906 | 24.191 | 148.382 |
| Wide durable delta full peak RSS | MiB | 271.547 | 271.719 | 86.781 |
| Wide durable delta reopen in a fresh process | ms | 117.993 | 117.601 | 11.630 |
| Wide durable delta commit and checkpoint | ms | 774.779 | 769.767 | 624.404 |
| Wide durable delta insert throughput | rows/s | 405,198.302 | 407,000.145 | 321,951.572 |
| Wide durable delta filtered SUM | ms | 13.025 | 12.878 | 44.008 |
| Wide durable delta point mutation and rollback | µs | 14.208 | 13.750 | 25.458 |

## Focused controls

Grouping uses an independently calculated digest, including short inputs,
logical gaps, collisions, high cardinality and a projection that takes the
general membership path. The decoder compares exact output and
re-encoding or the first malformed-input diagnostic. The dense ownership
fixture checks every signed cell of the original and reopened owners and
holds a predecessor live in its pinned control.

| Workload | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| Durable grouped COUNT, 32,992 rows and eight groups | µs | 309.333 | 102.209 |
| Dense grouped COUNT, 32,992 rows and eight groups | µs | 221.625 | 102.875 |
| Grouped COUNT across logical gaps | µs | 410.458 | 134.458 |
| Grouped COUNT with 100,000 distinct keys and a short output page | ms | 11.788 | 10.795 |
| Short grouped COUNT control | µs | 5.333 | 4.959 |
| Boxed decode of 8,192 rows by 30 columns | ms | 3.179 | 0.846 |
| Boxed decode with a late malformed cell | ms | 3.632 | 1.308 |
| Short boxed decode control | µs | 2.250 | 1.584 |
| Isolated wide resident bytes after releasing column owners | MiB | 185.719 | 5.000 |
| Isolated resident bytes after closing with a predecessor pinned | MiB | 65.219 | 12.469 |
| Isolated wide reconstruction | ms | 73.408 | 113.565 |
| Isolated small reconstruction control | µs | 205.000 | 648.208 |

The wide end-to-end path recovers the resident storage of closed dense
columns. The resident bytes of still-open columns stay close to the prior
measurement. Process RSS includes the anonymous mappings. The malloc heap
counters cover malloc allocations. The isolated owner probe initializes
and reads a synthetic wire fixture during reconstruction. The engine
reopen controls measure storage reads, validation and catalog construction
together.

The wide durable delta still constructs its live catalog on open. Its
resident footprint, data extent and durable checkpoint cost remain
separate from the consolidated-close gain. The three-pair integrated
matrix and the focused arms record current measurements only.

## Reproduction

Export `7e32b54bc63594e65008616d718f71e152fbe53c` into separate prior and
candidate trees. Verify the preceding campaign manifest in the prior tree.
Apply `native-residency.patch` only to the candidate tree and verify
`SOURCE_SHA256SUMS`. Build the native C++23 Release engine in both with
CMake, Ninja and the pinned formatter. Run the timings after correctness
profiles finish and use the exact candidate source.

Build the scale executable with the rationalized campaign's
`probes/build-scale-probe.sh TREE BUILD BIN` and the reference prefix from
the technical environment record. Use its `probes/build-engine-probe.sh
TREE BUILD PROBE_SOURCE BIN` for `group_runs_probe.cpp`,
`dense_column_reclaim.cpp` and `catalog_reopen_probe.cpp`. The engine
iteration supplies `run_catalog_decode.py`.

    python3 RATIONALIZED/probes/run_scale.py PRIOR CANDIDATE OUT --scratch SCRATCH --pairs 3 --reference
    python3 probes/run_group_runs.py PRIOR CANDIDATE OUT --pairs 5
    python3 ENGINE_ITERATION/run_catalog_decode.py PRIOR CANDIDATE OUT
    python3 probes/run_dense_column_reclaim.py PRIOR CANDIDATE OUT --pairs 7

[Preceding campaign](../native-sum-reopen-local-2026-12-06/README.md) ·
[Scale fixture and build source](../native-rationalized-rss-local-2026-12-05/probes) ·
[Decode driver](../native-engine-iteration-local-2026-12-05/README.md) ·
[Candidate patch](native-residency.patch) · [Source digests](SOURCE_SHA256SUMS) ·
[Environment](environment.txt) · [Executable digests](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-reopen-residency-local-2026-12-06/archived-observations.md)

- [Scale samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-reopen-residency-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-reopen-residency-local-2026-12-06/archived-observations.md)
- [Grouping samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-reopen-residency-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-reopen-residency-local-2026-12-06/archived-observations.md)
- [Decode samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-reopen-residency-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-reopen-residency-local-2026-12-06/archived-observations.md)
- [Dense ownership samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-reopen-residency-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-reopen-residency-local-2026-12-06/archived-observations.md)

## Verification

Native Release and ASan/UBSan each passed 90 CTest entries. ThreadSanitizer
passed 13 concurrency entries and the separate competing writer fault
with its formatting prerequisite. The installed package consumer passed.

The new oracles exercise large column growth and byte-exact round trips
with a live predecessor, boxed NULLs with an earlier rejected key and exact
grouping work acceptance followed by rejection at one additional group-column
visit.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)
