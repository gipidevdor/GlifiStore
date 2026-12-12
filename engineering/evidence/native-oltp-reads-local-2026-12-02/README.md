# Native OLTP reads, reopen and statement reuse

The control is clean source `2a9c8fac94ba20a0662a2275d5cdcc452989b3ec`.
The candidate is identified by the source manifest. Measurements use
Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0,
C++23 Release and Homebrew reference library 3.54.1. The probes use one
participant and rotate the order of control, candidate and reference.
[Environment](environment.log) [Source manifest](SOURCE_SHA256SUMS)
[Reproduction](reproduction.txt)

## Integrated reads at 100,000 rows

| Workload | Preceding GlifiStore | Candidate | Reference, new preparation | Reference, reuse |
| --- | ---: | ---: | ---: | ---: |
| Warm primary-key hit on file | 502.41 µs | 0.297 µs | 2.84 µs | 1.53 µs |
| Warm primary-key miss on file | 501.24 µs | 0.209 µs | 2.62 µs | 1.40 µs |
| Warm primary-key hit in memory | 0.835 µs | 0.300 µs | 1.54 µs | 0.399 µs |
| Ordered key range of 16 rows in memory | 4.846 ms | 1.023 µs | 4.22 µs | 2.01 µs |
| Ordered key range of 16 rows on file | 4.774 ms | 1.057 µs | 5.66 µs | 3.18 µs |
| Warm reopen and first query on file | 2.762 ms | 1.609 ms | 0.474 ms | |
| Top 16 without an index in memory | 27.401 ms | 27.213 ms | 4.450 ms | 4.443 ms |

Nine matched rotations verify ordered integer values, column names,
cardinality and exact digests. The 1,000-row controls and the filtered
count are in the summary. Warm reads operate on open handles and hot
query text. The reopen case measures a newly opened handle after a
completed checked file workload, with the system cache warm. Its total
is the median of the per-sample totals. The reference path completes
the original explicit WAL checkpoint for file seeding and mutations.
[Paired results](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-oltp-reads-local-2026-12-02/oltp-paired.jsonl) [Statistics](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-oltp-reads-local-2026-12-02/oltp-summary.csv)

The point path uses key order that was checked for the published file
catalog. The isolated file hit at 100,000 rows went from 502.83 to
1.247 µs before close. Sparse, nullable, unordered, small, memory and
previously pinned or privately edited owners are covered by the probes
or engine tests. The faster file read indexes the resident checked rows.
[Point results](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-oltp-reads-local-2026-12-02/point/point-paired.csv) [Point reproduction](point/reproduction.txt)

The range path selects only the requested window from the sorted key
sequence. On the qualified native library it charges the exact ordinary
sort work. The native comparator witness covers the relevant thresholds
and large inputs in Release and under sanitizers. The ordinary range
path is available when the library fingerprint is unsupported.
[Native sort work witness](range/sort-work-release.log)
[Range reproduction](range/reproduction.txt)

The ordered two-column catalog control compares eight canonical
payloads byte for byte and validates every decoded cell. The matched
100,000-row decode goes from 1.503 to 1.040 ms with the key first,
and from 1.524 to 1.042 ms with the key second. The dual-owner peak
RSS median increases by 32 KiB. File open uses the existing checked
persistence protocol.
[Codec results](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-oltp-reads-local-2026-12-02/storage/value-delta-paired.csv)
[Codec reproduction](storage/reproduction.txt)

## Isolated repeated syntax and INSERT

The cache retains one short parse per execution thread and rebinds
each call against its own current parameters and catalog. Short repeated
point queries measure 819.6 to 281.1 ns in thirteen matched processes.
Fresh input measures 821.7 to 846.5 ns. Oversized input measures 1065.6
to 1088.3 ns.

Twelve transactions per arm in each of three balanced process pairs
check the exact rows and aggregates. The 100,000-row memory INSERT
using repeated 128-row batches measures 17.570 to 0.843 ms end to end.
The reference with statement reuse measures 10.197 ms in the candidate
processes. This test times an entire transaction after schema setup.
[Cache results](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-oltp-reads-local-2026-12-02/cache/syntax-paired.jsonl)
[Statistics](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-oltp-reads-local-2026-12-02/cache/syntax-summary.csv)
[Cache reproduction](cache/reproduction.txt)

## Verification

[Native Release](release-tests.log) [ASan/UBSan](asan-ubsan.log)
[Installed consumer](installed-consumer.log) [ThreadSanitizer](tsan.log)
