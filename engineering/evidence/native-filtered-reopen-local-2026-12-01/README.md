# Native filtered counts, catalog reopen and reserved names

The controls use the exact preceding optimized sources over
`86fe0f316a6b3726fe29f76c21ce71899ea038f6`. The host was Apple M4 arm64,
macOS 27.2.1 (26B131), SDK 27.2 and Apple Clang 21.0.0. Paired Release
probes use C++23, `-O3` and `-DNDEBUG`. Each probe includes commands
and reverse patches for its captured control where needed.
[Candidate source](SOURCE_SHA256SUMS)
[Preceding pass](../native-point-publication-local-2026-12-01/README.md)

| Workload | Preceding source | Candidate |
| --- | ---: | ---: |
| COUNT of a NOT NULL column over a BIGINT range, 100,000 rows | 9.655 ms | 363.4 µs |
| Primary-key hit with the same aggregate, 100,000 rows | 7.256 ms | 1.302 µs |
| Primary-key miss with the same aggregate, 100,000 rows | 7.155 ms | 1.295 µs |
| Dense BIGINT catalog decode, 60,001 rows and 2 columns | 1.378 ms | 0.227 ms |
| Dense BIGINT catalog decode, 60,001 rows and 8 columns | 1.860 ms | 0.501 ms |
| Complete SELECT parse, 128 identifiers | 17.349 µs | 13.307 µs |

The links below point to the original raw measurements in immutable Git
revision `986025820228eec1e023347dc173d1ea6f16201f`.

The SQL probe uses nine alternating process pairs and verifies exact
aggregate results. Existing predicate and leaf work charges are preserved.
The nullable and COUNT(*) controls yield paired ratios of 0.991 and
0.998. [SQL results](https://github.com/gipidevdor/GlifiStore/blob/986025820228eec1e023347dc173d1ea6f16201f/engineering/evidence/native-filtered-reopen-local-2026-12-01/execution/filtered-count-paired.csv)
[Reproduction](execution/filtered-count-reproduction.txt)

Nine alternating Release process pairs cover dense and ordinary catalog
reopen. Four payloads agree byte for byte. Each process checks every
decoded cell, exact re-encoding, checked extent and CRC. The independent
sanitizer control exercises the first anomalous cell across block and
tail boundaries. [Catalog results](https://github.com/gipidevdor/GlifiStore/blob/986025820228eec1e023347dc173d1ea6f16201f/engineering/evidence/native-filtered-reopen-local-2026-12-01/storage/dense-catalog-paired.csv)
[Reproduction](storage/reproduction.txt)

Thirteen alternating process pairs cover reserved-name rejection and
ordinary parser controls. The 128-name fixture improves in every pair.
A deterministic differential witness checks exact relevant AST values
and diagnostics on 15,092 inputs. The 512-byte initial-byte length bitmap
is built at compile time. [Parser results](https://github.com/gipidevdor/GlifiStore/blob/986025820228eec1e023347dc173d1ea6f16201f/engineering/evidence/native-filtered-reopen-local-2026-12-01/frontend/reserved-name-paired.csv)
[Reproduction](frontend/reproduction.txt)

Short metadata validation controls excluded a wider SIMD padding grouping.
The retained observations describe the adopted changes.

The integrated `scripts/dev.sh verify` profile passed
[64 ASan/UBSan tests](asan-ubsan.log) and the [installed consumer](installed-consumer.log).
The integrated `scripts/dev.sh races` profile passed [11 ThreadSanitizer tests](tsan.log).
Formatting used clang-format 21.1.8.
