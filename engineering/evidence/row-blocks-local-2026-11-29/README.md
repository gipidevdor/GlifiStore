# Shared delta blocks and staged point updates

The baseline was `09f2533ee919141dce9019d42846a521bce48e04`. The optimized
native source was `47351d813a611a822a60eb35db0e782d386a28bc`. Both revisions use
the same comparator and v2 persistence protocol. Source hashes identify the
measured runtime and verification fixtures. The comparator reports an unknown
configure-time Git identity because builds used source exports. [Source hashes](SOURCE_SHA256SUMS)

## Historical native comparison

[Archived raw observations](https://github.com/gipidevdor/GlifiStore/tree/fa5d2501c4dce3e3122fa57cac192282c73ad6bd/engineering/evidence/row-blocks-local-2026-11-29)

Apple M4 with 16 GiB RAM, macOS 27.2.1 (26B131), APFS, Apple Clang 21.0.0,
C++23, CMake 4.5.0, Ninja and an external reference engine, version 3.54.1. Both builds used native Release
`-O3 -DNDEBUG`. Five paired fixtures used five samples per engine per revision.
The comparator alternated engine order by sample. Between fixtures, baseline
and optimized execution order alternated. All 100 samples passed the exact
result checks. File fixtures also checked reopened data and WAL retirement.

Recorded build and test commands are retained in the campaign logs.

The point fixture uses 1,000, 10,000 and 50,000 rows. It measures begin and
execution together, then commit. The bulk variants use 50,000 rows and omit
`--workload point-update`. The memory variant also uses `--mode memory` and
omits `--directory`. File bulk insert includes commit and the reference engine's explicit
TRUNCATE checkpoint. The reference engine uses WAL, FULL synchronous, fullfsync and
checkpoint_fullfsync with auto-checkpoint off in file mode.

| Workload | GlifiStore baseline median (ms) | GlifiStore optimized median (ms) | Paired reference optimized-run median (ms) |
| --- | ---: | ---: | ---: |
| File point prepare, 1,000 rows | 0.104 | 0.055 | 0.046 |
| File point prepare, 10,000 rows | 0.404 | 0.031 | 0.027 |
| File point prepare, 50,000 rows | 1.143 | 0.038 | 0.012 |
| File point commit through WAL retirement, 50,000 rows | 15.780 | 14.965 | 11.941 |
| File bulk insert, 50,000 rows | 49.920 | 49.009 | 27.034 |
| Memory bulk insert, 50,000 rows | 33.291 | 31.758 | 13.649 |
| File aggregate, 50,000 rows | 1.470 | 1.613 | 2.337 |
| Memory aggregate, 50,000 rows | 1.534 | 1.540 | 2.316 |

The file point prepare median at 50,000 rows fell 96.6 percent. The reference-engine
column for point commit includes its separately timed checkpoint. The
optimized file aggregate was 9.8 percent slower than the baseline on this
fixture. The small commit and bulk median shifts are descriptive observations
on this machine. The comparison covers one fixed-width point workload
and a bounded bulk insertion and aggregate workload.
[Validated summary](https://github.com/gipidevdor/GlifiStore/blob/fa5d2501c4dce3e3122fa57cac192282c73ad6bd/engineering/evidence/row-blocks-local-2026-11-29/performance-summary.json) · [50,000-row point baseline](https://github.com/gipidevdor/GlifiStore/blob/fa5d2501c4dce3e3122fa57cac192282c73ad6bd/engineering/evidence/row-blocks-local-2026-11-29/baseline-point-file-50000.jsonl) · [50,000-row point optimized](https://github.com/gipidevdor/GlifiStore/blob/fa5d2501c4dce3e3122fa57cac192282c73ad6bd/engineering/evidence/row-blocks-local-2026-11-29/optimized-point-file-50000.jsonl)

One peak RSS observation per process includes both engines and all setup,
sampling and verification. At 50,000 rows, point file RSS fell from 26.66 to
26.27 MiB, file bulk rose from 14.86 to 16.63 MiB, and memory bulk fell from
13.73 to 12.52 MiB. Per-engine RSS remains unmeasured.
[Mixed-process RSS](https://github.com/gipidevdor/GlifiStore/blob/fa5d2501c4dce3e3122fa57cac192282c73ad6bd/engineering/evidence/row-blocks-local-2026-11-29/mixed-process-rss.csv)

## Native verification

The same Ninja tree was reconfigured for Debug ASan/UBSan and then for
separate TSan. The former ran all 45 CTest entries with the external comparison enabled,
fatal ASan/UBSan settings and three CTest jobs. The installed CMake consumer
also passed. The latter used `glifistore_race_checks`, external comparison
disabled and `TSAN_OPTIONS=halt_on_error=1` with the concurrency label.
All six TSan tests passed. The C++23 policy inventory covered 49 owned source files.

The catalog tests check block identity, selective detachment, sharing of
owned TEXT and canonical v2 round-trip bytes. The file test pins a reader
across a point UPDATE, append and parallel HYBRID consolidation. It checks
published rows and exact base/delta placement after reopen. The storage
campaign passed 380 returned-error cases and 304 process cuts, including
328 sampled transfer prefixes.

Generic commit encoding and reopen still traverse or decode the entire
catalog. The first edit copies the affected table's directory of block
references and its edited block. Physical power-loss qualification, allocation
fault injection and an aggregate bound on simultaneously pinned snapshots
remain open.

- [ASan/UBSan](asan-tests.log)
- [Fault and process-cut summary](fault-summary.log)
- [TSan](tsan-tests.log)
- [Installed consumer](install-consumer.log)
- [Pinned formatting](format.log)
- [C++23 policy](cpp23-policy.log)
