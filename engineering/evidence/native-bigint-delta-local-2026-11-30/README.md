# Native BIGINT delta verification

Apple M4 arm64, macOS 27.2.1 (26B131), APFS, Apple Clang 21.0.0, macOS
27.2 SDK and C++23. The first isolated Release control compares packed
`Value` blocks and native signed cells. The integrated comparison uses native
signed cells in both builds and changes dense SUM traversal. Source manifests
identify the two isolated and the two integrated sources.
[Environment](environment.log) · [Isolated baseline](BASELINE_SHA256SUMS) ·
[Isolated BIGINT](SOURCE_SHA256SUMS) · [Integrated scalar](INTEGRATED_SHA256SUMS) ·
[Integrated vector](VECTOR_SHA256SUMS)

Tests exercise COW with pinned transactions, simultaneous UPDATE, DELETE and
reinsertion, parallel and consolidated input, exact V2 bytes and malformed
cell diagnostics. An offline import witness verifies base and native delta
rows against independent typed values. Dense SUM tests compare both strides
with scalar grouped traversal and an exact oracle across a partial tail,
signed extrema, overflow prefixes and the bounded work fallback.
[Operational model](../../../docs/spec/models/delta-row-ownership.md)

The Release compiler produced vectorization remarks for both specializations
of the unsigned modular sum and magnitude scan. The matched native control
uses the same host, driver and signed-cell representation, with nine fresh
process pairs each for file and memory. Each process checks the exact SQL
results and, for file, the reopened results and empty retired WAL.
[Compiler diagnostics](vectorization.log) · [Historical native control](https://github.com/gipidevdor/GlifiStore/blob/0d528b2d885925858100ade993da0862a59ebf59/engineering/evidence/native-reference-current-local-2026-11-30/README.md#controllo-nativo-della-riduzione-per-blocchi)

| Profile | Checks | Result |
| --- | ---: | --- |
| Isolated BIGINT Release | 67 | Passed |
| Integrated vector Release engine and formatter | 2 | Passed |
| Integrated vector ASan/UBSan | 64 | Passed |
| Integrated vector TSan and formatter | 11 | Passed |

Release used native Ninja and CTest with `--output-on-failure --no-tests=error
--timeout 120`. The focused integrated Release run selected `^engine$`.
The sanitizer build used Debug, `GLIFISTORE_SANITIZERS=ON`, and four CTest
jobs. The separate TSan build used `GLIFISTORE_THREAD_SANITIZER=ON`, built
`glifistore_race_checks`, and ran the `concurrency` label with one job.
[Release](release-ctest.log) · [Integrated Release](vector-engine-release.log) ·
[ASan/UBSan](vector-asan-ubsan.log) · [TSan](vector-tsan.log)
