# Native shared-workload comparison on Apple M4

GFS-EVID-NATIVE-REFERENCE-COMPARISON-20261205 measured Release on Apple M4,
macOS 27.2.1 (26B131), arm64, SDK 27.2, Apple Clang 21.0.0, CMake 4.5.1 and
Ninja 1.13.2. The independent reference library was version 3.54.1. File trials
used the internal solid-state APFS volume on AC power. Timed processes ran
serially between 07:46:12 and 07:48:43 UTC. The result identifies the bounded
fixtures and their effective API and file settings.
[Host and library](environment.log) · [Release settings](configure-release.log) ·
[Compile commands](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-reference-comparison-local-2026-12-05/compile-commands.json) · [Complete comparison matrix](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/matrix.csv)

This completed campaign's timed results are preserved in the
[immutable benchmark archive](https://github.com/gipidevdor/GlifiStore/tree/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05). The reproduction method, source
identity, probe sources and native correctness logs remain in the current checkout.

The candidate is base revision `55972c3dba4aef83706eb39298d5efa12f84f714` plus the
[measured source patch](source.patch). The [source checksums](SOURCE_SHA256SUMS)
identify the measured source. The build used an archive without Git metadata,
so configure-time revision and dirty fields in stock raw logs are `unknown`.
The patch and checksums identify the source independently of those fields.

## Accepted populations

| Family | Input scale | Exact checked observations |
| --- | --- | --- |
| [Bulk, aggregate, fixed-width point update](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/stock/stock-summary.csv) | 1,000, 10,000, 50,000, 100,000, memory and file | 144 pairs, at most 128 bound rows per INSERT. Verify the two sums and count, or every indexed row after the update. File trials verify after reopen. |
| [Warm reads and analytics](reads/README.md) | 1,000, 50,000, 100,000 in memory and 1,000, 100,000 on file | 45 paired cohorts across 14 read shapes with reference fresh and reused statements. Nine additional GlifiStore automatic-participation pairs. Exact labels, types, rows and order. |
| [Prepared bulk INSERT](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/writes/prepared-insert-summary.csv) | 1,000 and 100,000 in memory | 24 balanced triples. Reference fresh and reuse modes include initial preparation and finalization. |
| [Expanding TEXT, eight UPDATEs, DELETE and warm reopen](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/writes/point-and-batch-summary.json) | Between 1,000 and 100,000, memory and file by workload | 72 pairs with affected counts, exact stored values and reopened results. Open plus first keyed SELECT has its own interval. |
| [Transactional CREATE and mixed rollback](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/lifecycle/lifecycle-summary.csv) | 1,000 and 100,000, memory and file | 36 pairs. Check empty relation creation, then time DELETE, UPDATE, INSERT and subsequent rollback. Verify every seed row after rollback and after reopen. |
| [Opt-in paged point control](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/stock/paged/paged-summary.csv) | 512 rows on file | 18 pairs across the ordinary and opt-in layouts, with checked page-layout admission and reopened data. |
| [Isolated bulk process RSS](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/stock/rss/rss-summary.json) | 50,000 and 100,000 rows, memory and file | 36 pairs. One engine per process. Peak includes setup, insertion, aggregation, any reopen and exact validation. |

## Selected median latencies at 100,000 rows

The reference column uses a reused statement for reads and the prepared bulk
control. The stock aggregate and mutation comparisons use their declared ordinary
API. The matrix gives every population with the original nanoseconds or bytes.

| Workload | GlifiStore | Reference |
| --- | ---: | ---: |
| Prepared bulk INSERT, memory | 0.831 ms | 9.876 ms |
| Bulk INSERT, file through WAL retirement | 20.011 ms | 45.090 ms |
| Stock count and two sums, memory | 80.709 µs | 4.524 ms |
| Indexed point hit, warm memory | 0.281 µs | 0.406 µs |
| Indexed 16-row range, warm file | 0.996 µs | 3.198 µs |
| Filtered BIGINT count, warm memory | 32.543 µs | 2.921 ms |
| Nullable count, sum, min and max, warm memory | 4.509 ms | 6.318 ms |
| GROUP BY and HAVING, warm memory | 14.934 ms | 38.249 ms |
| DISTINCT, warm memory | 10.712 ms | 41.746 ms |
| Unicode LIKE, warm memory | 2.428 ms | 5.280 ms |
| Unindexed top 16, warm memory | 7.207 ms | 4.444 ms |
| Calendar-shaped TEXT range, warm memory | 33.781 ms | 7.270 ms |
| CASE and IN ordered window, warm memory | 28.599 ms | 2.786 ms |
| Fixed-width UPDATE, file through WAL retirement | 14.995 ms | 11.947 ms |
| Expanding TEXT UPDATE, file through WAL retirement | 20.736 ms | 11.970 ms |
| Eight fixed-width UPDATEs, file through WAL retirement | 15.002 ms | 11.758 ms |
| Indexed DELETE, file through WAL retirement | 41.406 ms | 10.968 ms |
| Mixed transaction and rollback, memory | 20.646 ms | 19.125 µs |
| Warm reopen plus first keyed SELECT | 1.651 ms | 0.437 ms |

The first in-memory query population uses one GlifiStore participant. In its
separate automatic-participation control, the filtered count moves from
32.460 to 14.660 µs and the wide owning text projection from 0.883 to
0.418 ms. The unindexed top 16 stays near 7.2 ms. The physically different
file layouts, prepared statements and participant modes remain separate.

## Persistence and resources

File samples read back reference WAL mode, `synchronous=FULL`, `fullfsync=ON`,
`checkpoint_fullfsync=ON` and disabled automatic checkpointing. GlifiStore uses
its standard file protocol. Reference native COMMIT and explicit `TRUNCATE`
are timed separately. The matched inclusive metric adds intervals from the
same sample. At 100,000 rows the reference fixed-width point COMMIT median
is 7.912 ms with live WAL, while the combined commit and retirement median
is 11.935 ms. GlifiStore completes both at a 14.971 ms median after preparation.
These are software protocol intervals. Physical equivalence and isolated flush
latency require separate evidence.

| Isolated 100,000-row process peak | GlifiStore | Reference |
| --- | ---: | ---: |
| Bulk and aggregate, memory | 14.47 MiB | 15.00 MiB |
| Bulk and aggregate, file | 16.47 MiB | 15.12 MiB |
| Warm read suite, memory | 42.52 MiB | 23.53 MiB |
| Warm read suite, file | 58.03 MiB | 18.78 MiB |
| Indexed DELETE, file | 39.36 MiB | 14.73 MiB |

Process peaks include fixture setup and result verification. The read suite
holds three tables with the stated row count in each. Files in the stock
100,000-row keyed update measured 1.75 MiB and 1.02 MiB after close for
GlifiStore and the reference respectively. File extents report occupancy.
Read plans are untimed. [Read RSS](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/reads/peak.csv) · [Plans](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/reads/plans.jsonl) ·
[Raw write phases and RSS](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/writes/point-and-batch-paired.jsonl)

## Reproduction and limits

Use a native matching source tree with the same toolchain, reference package
and formatter. If starting from the recorded base, apply the source patch
before checking the manifest. The existing immutable probe sources used by
the runner require access to the repository history. Execute the populations
serially in a new scratch directory.

```sh
sh reproduce.sh "$CANDIDATE_TREE" "$REFERENCE_PREFIX" "$NEW_RESULTS_DIRECTORY"
```

[Stock timing order](stock-run.log) · [Read timing order](reads/runner.log) ·
[Write timing order](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-reference-comparison-local-2026-12-05/writes/timed-run.utc) · [Write reproduction](writes/reproduction.md)

Exact DECIMAL, typed temporal and interval behavior run in the native suites.
The text range uses sortable calendar text on both engines. Joins, subqueries,
and general SQL windows remain outside the jointly admitted workload.
The measurements are local medians and ranges. Cache-cold open, concurrent
client throughput, physical durability and larger capacities remain separate
qualification work.

## Integrated correctness

Release and ASan/UBSan each passed all 80 checks, including the common SQL
logic suites. The TSan concurrency profile passed all 12 checks. The new
consolidation test uses a fixed commit order at the test-only boundary,
with an independent negative control and checked reopened state.
[Release](release-tests.log) · [ASan and UBSan](sanitizer-tests.log) ·
[TSan](tsan-tests.log) · [Consolidation evidence](../native-quality-review-local-2026-12-05/README.md) ·
[Artifact checksums](SHA256SUMS)
