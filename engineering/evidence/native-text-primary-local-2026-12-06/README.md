# Native comparison for TEXT primary keys

GFS-EVID-NATIVE-TEXT-PRIMARY-20261206 compares the immutable GlifiStore source
`20673ca1015cd17e41ffd5722b7ee2bd5966afba` with the SQL reference library
version 3.54.1. The source is reconstructed by the
[Darwin verification campaign](../native-darwin-codec-local-2026-12-06/README.md).
The [native environment](environment.log), [source digests](SOURCE_SHA256SUMS)
and [Release configuration](build-configuration.log) identify the measured
binaries. The [Release suite](release-tests.log) passed 91 entries.

## Fixture and timing

Both arms use one caller, identical bound values, one declared primary key,
no secondary indexes and a non-null BIGINT payload. The primary key is
either one 12-byte ASCII TEXT column or a 13-byte tenant and a 12-byte TEXT
code. The composite fixture repeats codes across groups of 128 rows.
Both engines insert in ascending key order. All key components explicitly
reject NULL. The reference uses its primary-key-organized `WITHOUT ROWID`
table. The separate [reference plans](reference-plans.log) exercise its
point and interval access.

The paired driver alternates fresh processes for each shape at 1,000 and
100,000 rows. File cohorts use 16 KiB reference pages and a 2,000 KiB
target cache. The reference memory-read cohort uses its default 4 KiB
pages. The reference memory-write cohort requests 16 KiB pages. File
writes verify WAL mode, FULL synchronous, fullfsync, checkpoint_fullfsync
and disabled automatic checkpoints. The time through WAL retirement
includes the reference's separate TRUNCATE checkpoint.

- Warm SELECT measures owning query output. The reference control reuses
  one prepared statement and binds distinct keys. GlifiStore uses its
  normal SQL API with the parser entry warmed. An extra reference arm at
  100,000 rows prepares and finalizes each read inside the interval.
  Every timed result is verified outside the interval, including misses
  whose components are individually present in the compound fixture.
  The ordered range returns 16 rows. The equivalent compound conjunction
  is timed separately from tuple equality.
- INSERT binds the same batches of at most 128 rows in one transaction
  after schema creation and input generation. UPDATE changes a non-key
  value and DELETE removes a separate row. Each point mutation has its
  own transaction. Preparation includes transaction admission and
  statement execution. File totals sum preparation, commit and checkpoint
  time through the empty WAL boundary. The intermediate extent probe
  runs outside the timing taken for that boundary. The exact final rows
  are checked in memory and again after file reopen.
- Lifecycle creates and verifies each file in separate processes.
  Measurement starts in a fresh process with a prewarmed filesystem
  cache and observes open, first primary-key lookup, current and peak
  RSS, and logical file extents. Each first lookup verifies its result.
  The measured process performs no complete scan or fixture load.

The timings are host-specific descriptive process medians. The paired
speedup in the CSV is the median of the reference-to-native ratios.
Fresh reads, durability phases and allocated file lengths have explicit
columns. The process-level p95 entries summarize each process's measured
query calls.

## Observations at 100,000 rows

| Workload | Unit | GlifiStore TEXT | Reference TEXT | GlifiStore pair | Reference pair |
| --- | --- | ---: | ---: | ---: | ---: |
| Warm point hit in memory | µs | 0.666 | 0.625 | 0.917 | 0.750 |
| Warm point miss in memory | µs | 0.417 | 0.417 | 0.667 | 0.500 |
| Warm point hit on file | µs | 1,185.125 | 1.750 | 0.958 | 1.875 |
| Warm point miss on file | µs | 1,179.458 | 1.583 | 0.708 | 1.625 |
| Ordered file interval, 16 rows | µs | 1,400.500 | 3.937 | 40,679.437 | 4.791 |
| Memory batch INSERT | ms | 2,314.651 | 24.351 | 48.505 | 30.782 |
| File batch INSERT through WAL retirement | ms | 2,208.250 | 56.991 | 74.932 | 69.016 |
| File point UPDATE through WAL retirement | ms | 35.954 | 11.969 | 21.983 | 11.956 |
| File point DELETE through WAL retirement | ms | 38.361 | 11.035 | 24.950 | 11.044 |
| Warm reopen and first primary-key lookup | ms | 6.994 | 0.748 | 10.639 | 0.760 |
| Peak RSS in the fresh reopen process | MiB | 14.516 | 6.172 | 19.453 | 6.156 |
| Logical main file extent before point changes | MiB | 2.516 | 2.313 | 4.234 | 3.844 |

The single TEXT `INSERT` uses the ordinary staged catalog path. The optimized
unary append guard accepts a BIGINT primary key. The measured file transaction
spends 2,187 ms in preparation and statement execution. The composite fixture
extends a validated ordered prefix and spends 48.35 ms in that interval.
[Append admission](../../../src/execution/executor.cpp#L8876) ·
[Ordinary statement staging](../../../src/core/database.cpp#L870)

The persisted catalog retains the composite key order and refreshes the
ordered unary witness for the admitted BIGINT shape. The single TEXT lookup
on file reaches the row scan. The composite equality admits a direct lookup
with the tuple syntax. The matching conjunction scans the rows and clocks
24.685 ms on file versus 1.917 µs on the reference. The reference plan uses
the primary key in both forms. [Catalog witnesses](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/src/catalog/catalog_codec.cpp#L1639) ·
[Tuple binding](../../../src/execution/executor.cpp#L5128) · [Reference plans](reference-plans.log)

The campaign recorded 140 read processes, 112 write processes and 56 reopen
processes. The [archived observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-text-primary-local-2026-12-06/archive.md) include both row counts,
the fresh prepared-statement control and the complete summary.

## Reproduction

Build the frozen source's native Ninja Release configuration with the pinned
formatter and the installed reference development library. Set `ROOT` to
the checkout containing this report, `BUILD` to that Release directory
and `WORK` to a new scratch directory. Copy this directory's `common`,
`reads`, `writes`, and `lifecycle` subdirectories into `WORK` to preserve
the relative includes. The [adapter builder](../native-reference-complete-local-2026-12-01/build-adapter.py)
uses the Release comparator flags and library paths.

```sh
tool="$ROOT/engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py"
probe="$ROOT/engineering/evidence/native-text-primary-local-2026-12-06"
python3 "$tool" "$BUILD" "$WORK/reads/text-reads.cpp" "$WORK/reads/text-reads"
python3 "$tool" "$BUILD" "$WORK/writes/text-key-writes.cpp" "$WORK/writes/text-key-writes"
python3 "$tool" "$BUILD" "$WORK/lifecycle/lifecycle.cpp" "$WORK/lifecycle/lifecycle"
mkdir "$WORK/fixtures"
python3 "$probe/run-campaign.py" reads "$WORK/reads/text-reads" "$WORK/fixtures" "$WORK/read.jsonl" --pairs 7 --fresh-reference
python3 "$probe/run-campaign.py" writes "$WORK/writes/text-key-writes" "$WORK/fixtures" "$WORK/write.jsonl" --pairs 7
python3 "$probe/run-campaign.py" lifecycle "$WORK/lifecycle/lifecycle" "$WORK/fixtures" "$WORK/reopen.jsonl" --pairs 7
python3 "$probe/summarize.py" "$WORK/summary.csv" "$WORK/read.jsonl" "$WORK/write.jsonl" "$WORK/reopen.jsonl"
```
