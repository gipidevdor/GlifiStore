# Borrowed INSERT and DISTINCT with typed column decoding

Historical campaign. The final measurements are stored at the immutable Git
revision linked below. The reproduction sources and correctness records
remain in this checkout.

GFS-EVID-NATIVE-INSERT-DISTINCT-BASE-DECODE-20261205 compares the
published revision `e01957ee387378040ed561adf8fd346290f8fde8` with the
working source on Apple M4 arm64, macOS 27.2.1, SDK 27.2 and Apple Clang 21.
The processes run serially under native Release. [Environment](environment.log) ·
[Source digests](SOURCE_SHA256SUMS) · [Measured patch](source.patch)

## Column decoder

The isolated codec probe reopens the same canonical payload in both builds.
It retains identical columns, key witnesses and bounds across decoders. Each
of nine alternating process pairs keeps 20 timed samples per build. The
typed decoder constructs each admitted nonnullable BIGINT cell directly
after checking its wire tag and remaining payload. Malformed cells use the
existing checked decoder at the original cursor.

| Catalog payload | Prior | Candidate |
| --- | ---: | ---: |
| 256 ordered keyed base rows | 6.709 µs | 3.125 µs |
| 100,000 ordered keyed base rows | 2.510 ms | 1.076 ms |
| 100,000 unkeyed base rows | 2.277 ms | 0.972 ms |
| 99,000 base rows and 1,000 delta rows | 2.425 ms | 1.079 ms |
| 100,000 rows, nullable control | 2.197 ms | 2.298 ms |

The 100,000-row keyed decoder improved 2.33×. The nullable control had a
4.6% higher median. These observations measure catalog decode only.
[Samples](https://github.com/gipidevdor/GlifiStore/blob/e24157ee1dc2bc0248ad159ab8b5bab23587cb5e/engineering/evidence/native-insert-distinct-base-decode-local-2026-12-05/base-decode/base-column-results.jsonl) ·
[Summary](https://github.com/gipidevdor/GlifiStore/blob/e24157ee1dc2bc0248ad159ab8b5bab23587cb5e/engineering/evidence/native-insert-distinct-base-decode-local-2026-12-05/base-decode/base-column-summary.csv) ·
[Reproduction](base-decode/reproduce-base-column.sh)

## INSERT preparation and immediate rollback

Eleven serial AB/BA process pairs per population time transaction start and
staging. Rollback starts immediately after staging. A separate untimed
repetition checks every private row, then the probe checks every original
published row after rollback. This keeps full result materialization out of
the rollback interval. Process peak includes seeding and staging.

| In-memory phase | Prior | Candidate |
| --- | ---: | ---: |
| Prepare 256 inserts after 1,000 rows | 62.125 µs | 59.875 µs |
| Prepare 4,096 inserts after 90,000 rows | 1.135 ms | 1.162 ms |
| Stage keyed DELETE, UPDATE and INSERT after 90,000 rows | 36.416 µs | 39.167 µs |
| Roll back the mixed transaction after 90,000 rows | 2.792 µs | 2.667 µs |

The 4,096-row case reduced median process peak by 144 KiB. The mixed case
reduced it by 80 KiB. The positional BIGINT path keeps a checked view of
the caller's values until installation, with constant auxiliary space for
staging the arguments. These measurements show a memory gain and higher
staging medians in the single-row, large-batch and mixed controls.
[Samples](https://github.com/gipidevdor/GlifiStore/blob/e24157ee1dc2bc0248ad159ab8b5bab23587cb5e/engineering/evidence/native-insert-distinct-base-decode-local-2026-12-05/append/append.jsonl) · [Medians by phase](https://github.com/gipidevdor/GlifiStore/blob/e24157ee1dc2bc0248ad159ab8b5bab23587cb5e/engineering/evidence/native-insert-distinct-base-decode-local-2026-12-05/append/append.csv)

To reproduce, compile the [probe](append/append-probe.cpp) with
`xcrun clang++ -O3 -std=c++23`, the project include directory and native
Release engine, grammar, storage and foundation archives. Link
`-framework CoreFoundation`. Run
`python3 append/run-append.py PRIOR_BINARY CANDIDATE_BINARY NEW_OUTPUT_DIRECTORY`
from this directory. [Measured binaries](append/binaries.sha256)

## Direct-column DISTINCT

Direct projections with stable cells borrow up to 16 cell addresses for
comparison. The executor creates an owning tuple after the original index
and result limits admit a novel row. Seven process pairs per case alternate
variant order and compare exact result labels, rows and value bytes.

| In-memory input | Prior | Candidate |
| --- | ---: | ---: |
| 1,000 rows, 32 distinct tuples | 198.500 µs | 88.667 µs |
| 100,000 rows, 32 distinct tuples | 19.713 ms | 8.686 ms |
| 100,000 rows, all tuples distinct | 40.607 ms | 34.330 ms |
| 100,000 packed BIGINT rows, ordinary path | 14.723 ms | 13.014 ms |

Whole-process peak for the repeated 100,000-row fixture increased by 32 KiB.
That measure includes seeding, output ownership and verification. The
result-copy reduction is tied to duplicate tuples. [Samples](https://github.com/gipidevdor/GlifiStore/blob/e24157ee1dc2bc0248ad159ab8b5bab23587cb5e/engineering/evidence/native-insert-distinct-base-decode-local-2026-12-05/distinct/raw.jsonl) ·
[Medians](https://github.com/gipidevdor/GlifiStore/blob/e24157ee1dc2bc0248ad159ab8b5bab23587cb5e/engineering/evidence/native-insert-distinct-base-decode-local-2026-12-05/distinct/summary.csv) · [Method](distinct/distinct-method.md) ·
[Measured binaries](distinct/binaries.sha256)

## Correctness and source identity

The Release suite passed 80 tests. ASan/UBSan ran on a source snapshot
reconstructed by applying the measured patch to the published prior revision.
That isolated suite passed 80 tests. Recompiling the catalog codec, database,
executor and buffer-pool objects from the snapshot matched the measured
Release objects byte for byte.
[Release](release-tests.log) · [ASan/UBSan](sanitizer-tests.log) ·
[Release object identities](release-object-identity.sha256)

The isolated TSan concurrency profile passed 12 tests. The targeted
concurrent writer fault test and its format prerequisite also passed.
[TSan](tsan-tests.log) · [Writer fault](tsan-writer-tests.log) ·
[Artifact checksums](SHA256SUMS)
