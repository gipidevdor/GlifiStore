# Native reference comparison after the integrated audit

The measured GlifiStore revision is `af0d1fec6478f5060110a758b9dbb62a63622e45`.
The reference library is version 3.54.1 with the same source ID and effective
settings as the previous campaign. Both engines ran on Apple M4 arm64, macOS
27.2.1 (26B131) and APFS. GlifiStore used one worker in native Release with
`-O3 -DNDEBUG`. The comparison retains its original seven workloads, nine
paired samples per fixture, and exact result checks. All 126 engine samples
passed and all 19 phase summaries were recalculated from raw observations.
[Environment](environment.log) · [Measured source hashes](SOURCE_SHA256SUMS) · [Prior campaign](../native-reference-recheck-local-2026-11-30/README.md)

## Inserts and aggregates at 50,000 rows

| Workload | GlifiStore median | Reference median | Faster in this fixture |
| --- | ---: | ---: | ---: |
| Bulk insert, memory | 22.771 ms | 13.550 ms | Reference, 1.68× |
| Bulk insert, file | 39.993 ms | 28.948 ms | Reference, 1.38× |
| Aggregate, memory | 1.591 ms | 2.274 ms | GlifiStore, 1.43× |
| Aggregate, file | 1.612 ms | 2.310 ms | GlifiStore, 1.43× |

The aggregate reads the entire unindexed table and returns a count and two
sums. All nine pairs favored GlifiStore for each aggregate. File inserts
include both engines' work through WAL retirement. The
previous GlifiStore file-insert median was 42.010 ms in a separate session,
with a reference median of 28.916 ms.

## Point UPDATE on file

| Rows and GlifiStore route | GlifiStore begin and UPDATE | Reference begin and UPDATE | GlifiStore commit through retirement | Reference commit through retirement |
| --- | ---: | ---: | ---: | ---: |
| 512, default v2 | 22.833 µs | 23.750 µs | 15.968 ms | 10.820 ms |
| 1,000, default v2 | 24.708 µs | 29.208 µs | 14.987 ms | 11.019 ms |
| 50,000, default v2 | 16.083 µs | 9.708 µs | 14.974 ms | 11.013 ms |
| 100,000, default v2 | 38.958 µs | 12.250 µs | 14.988 ms | 11.005 ms |
| 512, experimental paged v2 | 148.542 µs | 25.959 µs | 15.533 ms | 10.885 ms |

The file comparison adds the reference commit and its separately timed
checkpoint per sample before taking the median. GlifiStore retires its WAL
inside commit. The harness reads back the reference file synchronization and
checkpoint settings. Its exact row verification after reopen is outside the
timed intervals. The experiment covers the declared two-BIGINT fixtures and
leaves physical durability qualification as a separate gate.
[Raw observations](https://github.com/gipidevdor/GlifiStore/blob/019956947b262f27be0acfbf04b83e2da58e9a47/engineering/evidence/native-reference-post-audit-local-2026-11-30/comparison.jsonl) · [Validated distributions](https://github.com/gipidevdor/GlifiStore/blob/019956947b262f27be0acfbf04b83e2da58e9a47/engineering/evidence/native-reference-post-audit-local-2026-11-30/performance-summary.json)

## Reproduction

The stock driver uses the pinned build formatter and normal native development
target. The paged adapter modifies only a scratch copy of the comparison driver
and checks that its fixture takes the paged storage route. Both drivers link the
same measured engine archives. Three comparison cases and the required format
fixture passed. The owned database parent was empty after the runs.
[Checks](comparison-tests.log) · [Commands](reproduction.txt) · [Stock compile database](https://github.com/gipidevdor/GlifiStore/blob/019956947b262f27be0acfbf04b83e2da58e9a47/engineering/evidence/native-reference-post-audit-local-2026-11-30/compile-commands.json) · [Paged commands](https://github.com/gipidevdor/GlifiStore/blob/019956947b262f27be0acfbf04b83e2da58e9a47/engineering/evidence/native-reference-post-audit-local-2026-11-30/paged-compile-commands.json) · [Paged build](paged-build.log)
