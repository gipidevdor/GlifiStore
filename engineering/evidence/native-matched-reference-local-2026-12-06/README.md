# Matched native SQL reference comparison

GFS-EVID-NATIVE-MATCHED-REFERENCE-20261206 measures GlifiStore revision
`5c23115931bee0b995cea1f1f4d99c6ce8c71dea` against the independent SQL
reference engine, version 3.54.1. The [environment record](environment.log)
identifies the loaded library, macOS 27.2.1, Apple M4, 16 GiB RAM and internal
APFS storage on AC power. The [Release suite](release-tests.log) passed 91
tests before the timing campaign.

The [timing record](campaign.log) contains 257 verified pairs and 60 verified
triples across the six probe families. All timed runs were serial. Stock,
warm read, lifecycle and write populations used one GlifiStore participant.
The scale probe used the product defaults, with a separate consolidated
population. The stock and scale reference paths prepare statements for each
call. The dedicated reuse controls prepare and reset reusable statements.
GlifiStore can reuse its parsed representation through the normal SQL API.

The [follow-up controls](follow-up.md) verify the INSERT call boundary, count
native full-sync requests, compare 4 KiB and 16 KiB reference pages and add a
third engine in matched analytical populations through ten million rows.

## Selected medians

| Workload at 100,000 rows | GlifiStore | Reference |
| --- | ---: | ---: |
| Memory batch INSERT, reuse control | 0.740 ms | 10.225 ms with reuse, 27.078 ms fresh |
| Memory point SELECT hit | 0.335 µs | 0.406 µs with reuse |
| Memory point SELECT miss | 0.278 µs | 0.273 µs with reuse |
| Memory ordered range of 16 rows | 1.120 µs | 2.072 µs with reuse |
| Memory filtered COUNT | 34.0 µs | 2,926.5 µs with reuse |
| Memory ordered DISTINCT | 5.873 ms | 41.771 ms with reuse |
| Memory unindexed Top 16 | 7.017 ms | 4.441 ms with reuse |
| File batch INSERT through WAL retirement | 17.970 ms | 45.071 ms |
| File point UPDATE through WAL retirement | 14.992 ms | 10.974 ms |
| File primary-key DELETE through WAL retirement | 17.998 ms | 11.914 ms |
| File variable-width TEXT UPDATE through WAL retirement | 20.310 ms | 11.900 ms |
| File mixed mutation and rollback | 18.417 µs | 26.417 µs |
| File warm reopen and first SELECT after eight updates | 0.845 ms | 0.433 ms |

File INSERT throughput is about 5.56 million and 2.22 million rows/s
respectively, calculated from the stock latencies. The stock point UPDATE
records a reference COMMIT median of 6.932 ms before the separately measured
checkpoint. The inclusive comparison uses each pair's measured commit
through WAL retirement. File-mode reference runs requested WAL, FULL
synchronization, fullfsync, checkpoint_fullfsync and disabled automatic
checkpoints. Settings and checkpoints were read back or checked by their
probes. Physical durability qualification remains open.

### Single table with 100,000 rows and 30 columns on file

| Measurement | GlifiStore delta | GlifiStore consolidated | Reference |
| --- | ---: | ---: | ---: |
| Warm filtered SUM | 183.65 µs | 10.29 µs | 5,224.90 µs |
| Warm grouped COUNT | 0.605 ms | 0.307 ms | 19.770 ms |
| Time through preparation for reads | 318.64 ms | 369.28 ms | 365.60 ms |
| Close and reopen with OS cache | 12.29 ms | 4.55 ms | 0.85 ms |
| Peak RSS of the whole process | 58.10 MiB | 81.15 MiB | 11.35 MiB |
| Logical main file extent | 25.78 MiB | 25.78 MiB | 8.97 MiB |

Consolidation takes a median 50.60 ms in the wide file population and is
included in preparation for reads. The scale reopen stops before the
verification query. The batch-of-eight probe separately measures reopen
and first SELECT as an inclusive interval. Peak RSS spans setup, queries
and reopen in an isolated process. File extents report logical length.
These medians describe the selected shapes and statement lifecycles.

## Raw observations and summaries

| Population | Raw and summarized results |
| --- | --- |
| Stock, nine pairs per shape | [Raw](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/stock/raw.jsonl.gz) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/stock/summary.csv) |
| Warm reads, seven pairs per shape | [Raw](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/reads/paired.jsonl.gz) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/reads/summary.csv) · [RSS](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/reads/peak.csv) · [Untimed plans](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/reads/plans.jsonl.gz) |
| Scale, six backend orders per shape | [Raw](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/scale/raw.jsonl.gz) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/scale/summary.csv) |
| Lifecycle, nine pairs per shape | [Raw](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/lifecycle/raw.jsonl.gz) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/lifecycle/summary.csv) |
| Durable DELETE, variable-width UPDATE and eight-update batch, seven pairs per shape | [DELETE raw](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/writes/keyed-delete-raw.jsonl.gz) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/writes/keyed-delete-summary.json) · [Variable-width raw](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/writes/variable-width-raw.jsonl.gz) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/writes/variable-width-summary.json) · [Batch raw](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/writes/extended-raw.jsonl.gz) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/writes/extended-summary.json) |
| Prepared INSERT, 12 triples per size | [Raw](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/writes/prepared-insert-raw.jsonl.gz) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/writes/prepared-insert-summary.csv) |

Raw durations are nanoseconds. Byte counters are exact bytes. Summary ratios
where present take the median of paired reference-to-GlifiStore durations.
Scale warm latency uses the median of five repetitions within each process,
then the median across the six processes per engine. Ratios above one favor
GlifiStore. The scale report excludes a durable COMMIT-only ratio because
its reference interval ends before checkpoint.

## Reproduction

Use the recorded source revision and check [source digests](SOURCE_SHA256SUMS).
Configure an out-of-tree native Ninja Release build with the installed
reference development library, the pinned formatter, the opt-in reference
and comparison CMake flags shown in the [cache record](configuration/cache.log).
Build the default targets and `glifistore_reference_scale`.
The [compile database](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-matched-reference-local-2026-12-06/configuration/compile-commands.json.gz) and
[adapter arguments](configuration/) preserve the selected configuration.

Use a fresh scratch directory with empty `tools`, `data` and `results`
subdirectories. Copy the following retained inputs from the benchmarked
source into `tools`:

- `engineering/evidence/native-reference-comparison-local-2026-12-05/reads/warm-reads.cpp`
- `engineering/evidence/native-reference-comparison-local-2026-12-05/lifecycle/lifecycle.cpp`
- `engineering/evidence/native-reference-comparison-local-2026-12-05/writes/{keyed-delete.cpp,run-writes.py}`
- `engineering/evidence/native-reference-comparison-local-2026-12-02/extended/{extended.cpp,variable-width.cpp}`
- `engineering/evidence/native-reference-complete-local-2026-12-01/prepared/{prepared-insert.cpp,summarize-insert.py}`

Build each C++ source in `tools` with
`python3 engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py BUILD INPUT OUTPUT`.
Name each executable after its source stem. Copy [the scale driver](run-scale.py)
to the scratch root. Run [the campaign driver](run-campaign.sh) with
`SOURCE BUILD SCRATCH`. After the campaign, run the prepared control with
the same adapter and the following arguments:

```sh
python3 "$SCRATCH/tools/run-writes.py" "$SCRATCH/data" "$SCRATCH/results/writes/prepared-insert" \
    --configure-revision 5c23115931bee0b995cea1f1f4d99c6ce8c71dea \
    --reference-version 3.54.1 --only prepared-insert
```
