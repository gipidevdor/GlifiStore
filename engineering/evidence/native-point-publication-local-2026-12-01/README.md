# Native point reads, catalog output and publication

The controls use released source `86fe0f316a6b3726fe29f76c21ce71899ea038f6`.
The host was Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2 and Apple Clang
21.0.0. Paired Release probes use C++23, `-O3` and `-DNDEBUG`.
The [source manifest](SOURCE_SHA256SUMS) identifies the integrated candidate.

| Workload | Baseline | Candidate |
| --- | ---: | ---: |
| In-memory primary-key hit, 100,000 rows | 492.46 µs | 1.12 µs |
| In-memory primary-key miss, 100,000 rows | 490.78 µs | 0.884 µs |
| Primary-key filtered COUNT, 100,000 rows | 364.21 µs | 1.10 µs |
| Dense BIGINT catalog encode, 60,001 rows and 8 columns | 2.171 ms | 1.175 ms |
| Immutable publication, no occupied hazard slots | 162.42 ns | 118.52 ns |
| Immutable publication, one paused hazard | 325.98 ns | 208.17 ns |
| Immutable publication, 128 paused hazards | 6.325 µs | 5.526 µs |
| Complete parse, 32 KiB before the first doubled delimiter | 60.37 µs | 3.61 µs |

The links below point to the original raw measurements in immutable Git
revision `c85393b161156639ebbcad445d2b6ebd34e31160`.

The SQL cases use nine alternating process pairs. Each verifies exact
results for the same fixture. An ordinary range scan and a four-row
point query are controls. The point witness keeps the observable work
charge, projection and error order. [SQL results](https://github.com/gipidevdor/GlifiStore/blob/c85393b161156639ebbcad445d2b6ebd34e31160/engineering/evidence/native-point-publication-local-2026-12-01/execution/memory-point-read-paired.csv)
[Reproduction](execution/memory-point-read-reproduction.txt)

The catalog probe uses nine alternating pairs, validates all fixture cells
and compares exact payloads. The small and nullable controls preserve the
ordinary behavior. A sanitizer witness compares cap failure ahead of a
malformed later schema. [Catalog results](https://github.com/gipidevdor/GlifiStore/blob/c85393b161156639ebbcad445d2b6ebd34e31160/engineering/evidence/native-point-publication-local-2026-12-01/storage/dense-catalog-paired.csv)
[Reproduction](storage/reproduction.txt)

The publication probe uses eleven alternating pairs. Each process checks
published generation, retired-node bounds, protected lifetime, reclamation
and slot exhaustion. Allocation and oracle work stay outside the measured
publication loop. [Publication results](https://github.com/gipidevdor/GlifiStore/blob/c85393b161156639ebbcad445d2b6ebd34e31160/engineering/evidence/native-point-publication-local-2026-12-01/publication-paired.csv)
[Reproduction](publication-reproduction.txt)

The frontend uses thirteen alternating pairs and checks exact AST values.
The long-prefix gain applies to a late doubled delimiter. Other workloads,
including dense escapes, are controls. The final frontend regression was
also compiled and run under ASan/UBSan with the measured production parser.
[Parser results](https://github.com/gipidevdor/GlifiStore/blob/c85393b161156639ebbcad445d2b6ebd34e31160/engineering/evidence/native-point-publication-local-2026-12-01/frontend/quote-paired.csv) [Reproduction](frontend/reproduction.txt)
[Final frontend sanitizer witness](frontend/sql-sanitizers.log)

The integrated `scripts/dev.sh verify` profile passed
[64 ASan/UBSan tests](asan-ubsan.log) and the [installed consumer](installed-consumer.log).
The integrated `scripts/dev.sh races` profile passed [11 ThreadSanitizer tests](tsan.log).
Formatting used clang-format 21.1.8.
