# Native SQL, scheduling and storage optimizations

The local Release comparisons used Apple M4 arm64, macOS 27.2.1 (26B131),
SDK 27.2 and Apple Clang 21.0.0 with C++23, `-O3` and `-DNDEBUG`.
The baseline is `0d528b2d885925858100ade993da0862a59ebf59`.
Candidate paths and digests are recorded in [the source manifest](SOURCE_SHA256SUMS).

## Integrated Release comparisons

The two variants alternate first and second across nine process pairs.
The unit is the median time per timed operation. Projection and COUNT
use nine observations per process. Table creation and result checks are
outside the SQL timing. The append oracle checks every stored cell, row
count and two sums. Projection checks column labels, every cell and
each pair's digest. CRC compares against a portable checksum oracle.
Parallel callbacks check every index, including partial final ranges.

| Workload | Baseline | Candidate |
| --- | ---: | ---: |
| In-memory BIGINT append, 49,152 rows | 26.46 ms | 9.97 ms |
| Serial projection, 16 input columns, filter and pagination | 4.28 ms | 1.87 ms |
| Serial projection, 2 input columns, filter and pagination | 3.14 ms | 1.78 ms |
| COUNT of a NOT NULL column, 50,000 rows | 146.46 µs | 0.92 µs |
| Parallel projection, 50,000 rows | 426.21 µs | 428.63 µs |
| Four participants, 131,075 inexpensive callbacks | 5.62 ms | 0.28 ms |
| Four participants, 64 inexpensive callbacks | 2.84 µs | 2.83 µs |
| CRC difference, 16 KiB | 1.995 µs | 1.205 µs |
| Nullable block admission, 256 rows | 96.83 ns | 17.25 ns |
| Nullable block admission, 3 rows | 9.68 ns | 10.11 ns |

The callback probe measures the foundation scheduler and inexpensive
callbacks, outside SQL. The CRC difference measures checksum preparation
before file writes. COUNT keeps the original logical work charge.
[Raw pairs](https://github.com/gipidevdor/GlifiStore/blob/86fe0f316a6b3726fe29f76c21ce71899ea038f6/engineering/evidence/native-path-optimization-local-2026-12-01/paired.csv) · [Medians](https://github.com/gipidevdor/GlifiStore/blob/86fe0f316a6b3726fe29f76c21ce71899ea038f6/engineering/evidence/native-path-optimization-local-2026-12-01/summary.csv)

## Focused frontend and catalog comparisons

Fifteen alternating parser process pairs per fixture give median paired
time ratios of 0.725 for mixed SELECT, 0.576 for bulk INSERT and 0.634 for
typed values. The quoted long-text and doubled-quote controls are near
parity. Standalone scalar pairs cover DATE, clock times and zoned and
civil timestamps. DATE retains its calibrated baseline path.
[Parser observations](https://github.com/gipidevdor/GlifiStore/blob/86fe0f316a6b3726fe29f76c21ce71899ea038f6/engineering/evidence/native-path-optimization-local-2026-12-01/frontend-paired.csv) · [Parser summary](https://github.com/gipidevdor/GlifiStore/blob/86fe0f316a6b3726fe29f76c21ce71899ea038f6/engineering/evidence/native-path-optimization-local-2026-12-01/frontend-summary.txt)
· [Scalar observations](https://github.com/gipidevdor/GlifiStore/blob/86fe0f316a6b3726fe29f76c21ce71899ea038f6/engineering/evidence/native-path-optimization-local-2026-12-01/scalar-fields-candidate.csv) · [Scalar summary](https://github.com/gipidevdor/GlifiStore/blob/86fe0f316a6b3726fe29f76c21ce71899ea038f6/engineering/evidence/native-path-optimization-local-2026-12-01/scalar-fields-summary.txt)

Eleven alternating process pairs per catalog case use 60,000 keys split
between base and delta. The versions agree on exact payload bytes and
decoded rows. Ordered DATE decode passes from 6.865 to 2.188 ms, with a
process peak RSS change from 14,893,056 to 11,337,728 bytes. Ordered TEXT
decode passes from 10.858 to 3.519 ms. Late DATE and TEXT inversions
exercise fallback membership. The BIGINT count and decode medians remain
within 1% in this probe.
[Catalog observations](https://github.com/gipidevdor/GlifiStore/blob/86fe0f316a6b3726fe29f76c21ce71899ea038f6/engineering/evidence/native-path-optimization-local-2026-12-01/typed-catalog/typed-key-paired.csv) · [Catalog summary](https://github.com/gipidevdor/GlifiStore/blob/86fe0f316a6b3726fe29f76c21ce71899ea038f6/engineering/evidence/native-path-optimization-local-2026-12-01/typed-catalog/summary.txt)

## Verification

The integrated `scripts/dev.sh verify` profile passed
[64 ASan/UBSan tests](asan-ubsan.log) and the [installed consumer](installed-consumer.log).
`scripts/dev.sh races` passed [11 ThreadSanitizer tests](tsan.log).
Native witnesses cover uneven claims and cancellation, bounded work
diagnostics, typed primary-key order, malformed inputs, transaction
rollback and exact snapshot and replay bytes. Formatting used the pinned
clang-format 21.1.8.
[Build and probe commands](reproduction.txt)
