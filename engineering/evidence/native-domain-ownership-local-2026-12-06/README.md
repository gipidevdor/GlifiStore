# Native internal ownership refinement

GFS-EVID-NATIVE-DOMAIN-OWNERSHIP-20261206 compares the exact preceding
working source with the integrated representation on Apple M4 arm64.

| Boundary | Authoritative value | Check at transition |
| --- | --- | --- |
| Transaction handle | Unique active context with database and pinned snapshot owners | A retryable outcome keeps the context. A terminal outcome releases it. |
| JOIN operand | Pinned table borrow, owning result rows or scoped private delta | The frame retires a private delta after its last read and before the next correlated invocation. |
| Synchronous batch | Stack batch and prefix of workers that accepted a borrow | The caller classifies callback failure after acknowledgment. The guard drains any remaining accepted job. |
| Item partition | Extent divided by the admitted count and its remainder | The requested count is bounded by the item extent. Each valid index describes a disjoint nonempty range. |
| BIGINT decoding | Checked byte window and prefix tied to its source position | The reader settles a joined prefix at its cursor and keeps the ordinary failure order. |

The models are [transaction and batch ownership](../../../docs/spec/models/engine-concurrency.md),
[range admission](../../../docs/spec/models/parallel-engine-admission.md),
[relational JOIN](../../../docs/spec/models/relational-joins.md), and
[catalog codec bounds](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/catalog-codec-bounds.md).
The [runtime guide](../../../docs/doxygen/architecture.md) describes the
ownership boundaries and its diagram shows the observed scopes.

## Matched native observations

Transaction and codec observations use five fresh-process pairs. Worker
and JOIN observations use seven. The transaction probe checks exact
committed rows, handle states and retained handle counts. It reports RSS
while retaining those handles, after fixture construction. Worker runs
reuse an executor, check every final indexed value and measure a median
across batches. JOIN timing checks counts or verifies each owning result.
Codec timing begins with the same checked canonical input in memory and
compares matching one- and four-participant schedules. Peak residency
includes fixture setup.

Retaining 120,000 completed read-only transaction handles reduces RSS
from 28.625 to 6.484 MiB. Retaining the same number of active handles
uses 28.625 MiB in both arms. With 24,000 retained write-commit handles,
RSS falls from 10.391 to 5.969 MiB.

| Transaction | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| commit latency | µs | 0.058 | 0.052 |
| read-commit latency | µs | 0.493 | 0.496 |
| rollback latency | µs | 0.046 | 0.048 |
| write-commit latency | µs | 1.153 | 1.131 |
| write-rollback latency | µs | 0.953 | 0.945 |
| retain-commit latency | µs | 0.060 | 0.052 |
| retain-rollback latency | µs | 0.051 | 0.050 |
| retain-write latency | µs | 1.158 | 1.123 |
| retain-active latency | µs | 0.050 | 0.048 |
| retain-small latency | µs | 0.061 | 0.054 |
| retain-commit RSS after | MiB | 28.625 | 6.484 |
| retain-rollback RSS after | MiB | 6.500 | 6.500 |
| retain-write RSS after | MiB | 10.391 | 5.969 |
| retain-active RSS after | MiB | 28.625 | 28.625 |
| retain-small RSS after | MiB | 5.641 | 5.547 |

| Worker dispatch | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| serial | µs | 0.052 | 0.052 |
| single | µs | 0.005 | 0.006 |
| short | µs | 1.470 | 1.480 |
| uneven | µs | 6.988 | 7.155 |
| wide | µs | 273.660 | 270.564 |

| JOIN operand | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| small | µs | 12.584 | 12.417 |
| count | µs | 7,115.750 | 7,157.708 |
| derived-short | µs | 17.041 | 17.375 |
| derived-blocks | µs | 1,474.416 | 1,466.750 |
| lateral | µs | 292.708 | 291.042 |

| Catalog codec | Unit | Prior 1 | Prior 4 | Candidate 1 | Candidate 4 |
| --- | --- | ---: | ---: | ---: | ---: |
| short first | µs | 118.959 | 107.666 | 111.958 | 111.625 |
| short repeated | µs | 72.208 | 75.291 | 74.542 | 73.791 |
| boundary first | µs | 196.750 | 188.500 | 202.417 | 188.875 |
| boundary repeated | µs | 155.167 | 99.541 | 154.459 | 99.125 |
| wide first | µs | 2,862.875 | 2,226.500 | 2,455.750 | 2,188.834 |
| wide repeated | µs | 2,565.917 | 1,391.709 | 2,265.209 | 1,545.125 |
| base-short first | µs | 137.042 | 129.167 | 146.833 | 131.458 |
| base-short repeated | µs | 56.209 | 56.292 | 56.250 | 56.208 |
| base-mixed first | µs | 2,846.791 | 2,539.375 | 2,892.542 | 2,536.375 |
| base-mixed repeated | µs | 2,466.000 | 1,834.041 | 2,413.958 | 1,850.625 |

| Isolated codec repeat | Unit | Prior 1 | Prior 4 | Candidate 1 | Candidate 4 |
| --- | --- | ---: | ---: | ---: | ---: |
| wide first | µs | 2,511.417 | 2,200.334 | 2,527.666 | 2,205.917 |
| wide repeated | µs | 2,372.417 | 1,965.708 | 2,284.500 | 1,420.542 |
| wide peak | MiB | 38.609 | 39.203 | 38.578 | 39.234 |
| large first | µs | 8,017.250 | 7,495.666 | 8,069.792 | 7,005.792 |
| large repeated | µs | 7,359.083 | 5,055.708 | 7,441.167 | 5,077.541 |
| large peak | MiB | 108.812 | 109.234 | 108.812 | 109.203 |

The isolated codec repeat uses nine fresh-process pairs to check the
first and repeated observations for wide packed catalogs. The initial
wide four-worker repeated median rose from 1.392 to 1.545 ms. The isolated
repeat's median of paired ratios was 1.003 for `wide` and 1.005 for `large`,
with peak RSS within 0.04 MiB in both shapes. The 515-item dispatch and
short derived JOIN show small costs of 0.167 and 0.334 µs in their medians.

## Reproduction

Export `7e32b54bc63594e65008616d718f71e152fbe53c` into separate roots. Apply
in sequence the composite, key permutation, adaptive parallel and parallel
paths patches retained below. Verify the preceding campaign's source
manifest on both roots. Apply `domain-ownership.patch` to the candidate
and verify this campaign's source manifest. Build native Release archives
with CMake, Ninja and the pinned formatter. Build the matching C++ probes
using the existing helper with each tree and archive set.

    python3 probes/run_transaction_context.py PRIOR CANDIDATE OUT --pairs 5
    python3 probes/run_worker_dispatch.py PRIOR CANDIDATE OUT --pairs 7
    python3 probes/run_join_operand.py RETAINED_JOIN_DRIVER PRIOR CANDIDATE OUT --pairs 7
    python3 RETAINED_CODEC_DRIVER PRIOR CANDIDATE OUT --pairs 5 --scratch SCRATCH --phase codec --shape short --shape boundary --shape wide --shape base-short --shape base-mixed
    python3 RETAINED_CODEC_DRIVER PRIOR CANDIDATE REPEAT --pairs 9 --scratch SCRATCH --phase codec --shape wide --shape large

[Composite patch](../composite-primary-key-local-2026-12-06/composite-candidate.patch) ·
[Key patch](../native-key-permutation-local-2026-12-06/key-permutation.patch) ·
[Adaptive patch](../native-adaptive-parallel-local-2026-12-06/adaptive-parallel.patch) ·
[Preceding campaign](../native-parallel-paths-local-2026-12-06/README.md) ·
[Probe build helper](../native-rationalized-rss-local-2026-12-05/probes) ·
[Retained JOIN driver](../native-parallel-paths-local-2026-12-06/probes/run_parallel_join.py) ·
[Retained codec probe](../native-parallel-paths-local-2026-12-06/probes/catalog_reopen_refinement.cpp) ·
[Retained codec driver](../native-parallel-paths-local-2026-12-06/probes/run_catalog_reopen_refinement.py)

[Candidate patch](domain-ownership.patch) · [Source digests](SOURCE_SHA256SUMS) ·
[Environment](environment.txt) · [Executable digests](executables.sha256)

- [Transaction samples](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/transaction-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/transaction-summary.csv)
- [Worker samples](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/worker-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/worker-summary.csv)
- [JOIN samples](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/parallel-join-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/parallel-join-summary.csv)
- [Codec samples](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/packed-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/packed-summary.csv)
- [Isolated codec repeat](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/repeat-packed-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-domain-ownership-local-2026-12-06/repeat-packed-summary.csv)

## Verification

Release and ASan/UBSan each passed 91 CTest entries. ThreadSanitizer passed
14 concurrency entries and the separate competing writer fault. The
installed package consumer and the isolated Doxygen/Graphviz build passed.

The witnesses include active handle transfer and retry, pinned generations,
a final correlated evaluation failure with exact owned results after
retry, partial and malformed wire frontiers, exact-once callback dispatch
and reuse after failure, and balanced ranges at the maximum item extent.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log) · [Doxygen and Graphviz](doxygen.log)
