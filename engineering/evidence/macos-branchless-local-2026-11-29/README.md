# Native branchless paths and Metal ordering

Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0, C++23,
CMake 4.5.0 and Ninja. Release samples used `-O3 -DNDEBUG` and the standard
native target. The figures are descriptive medians for the retained workloads.
[Source hashes](SOURCE_SHA256SUMS) · [Raw and summarized measurements](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-branchless-local-2026-11-29/performance-summary.json)

## CPU paths

| Fixture | Reference | Selected |
| --- | ---: | ---: |
| Complete parse, mixed-case SELECT | 3.16 µs | 2.13 µs |
| Complete parse, 128-row INSERT | 187.30 µs | 107.77 µs |
| Complete parse, 64 KiB quoted text | 610.91 µs | 5.44 µs |
| Filtered COUNT, mixed signed BIGINT and NULL | 2,551.13 µs | 85.06 µs |
| Filtered COUNT, irregular NULL tags | 750.96 µs | 33.00 µs |
| Hot pager read, 32 KiB | 119.92 µs | 7.71 µs |
| Sparse pager reopen, 65,536 page capacity | 216.18 µs | 54.85 µs |
| Sparse index leaf validation, 16 KiB | 7.89 µs | 0.19 µs |

The parser benchmark checks returned AST fields on every fixture and times
complete calls using the same lexer in each build. It uses 13 alternating
process pairs per fixture. The executor benchmark checks results on eight
columns, 32,768 consolidated rows and 17 delta rows. Its final retest used 18
process samples per variant in balanced order with identical support objects.
The selected order-mask kernel has one numeric scan body. It reduced the
executor text section by 4,228 bytes relative to the trial with six numeric
bodies. Paged SELECT measured 1.205 → 1.172 ms, and grouped aggregation
3.677 → 3.709 ms. Both plain count controls stayed within 1% of reference.
[Parser samples](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-branchless-local-2026-11-29/parser.csv) · [Executor samples](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-branchless-local-2026-11-29/filtered-count.csv)

To reconstruct the comparison executables, build the Release benchmark targets
in the [development guide](../../../docs/development/macos-optimization.md).
Compile the reference parser from `git show 79ea44a:src/parser/parser.cpp`.
Apply the [recorded reverse patch](executor-reference.patch) with
`git apply --unidiff-zero` in a scratch tree containing the selected executor
source at its normal relative path. Obtain
the matching compile command from `compile_commands.json`, using the original
object member basename. Copy the selected `libglifistore_grammar.a` or
`libglifistore_engine.a`, replace the corresponding member using `ar -r`,
and rerun the matching Ninja link command with the reference archive. Use the
same fixture arguments and alternate reference and selected order.

The pager and index benchmark used nine alternating fresh-process pairs with
one written page per pager fixture and a 3-byte snapshot. Read operations were
warm. The page read includes record-header and payload validation as well as
the native read. Separate reopen and leaf/branch scenarios exercise metadata
and reserved padding. [Storage samples](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-branchless-local-2026-11-29/storage-byte-checks.csv) ·
[Exact build and run method](storage-byte-checks-method.txt) ·
[Measured storage source hashes](storage-tested-source.sha256)

Apple Clang emits conditional selection for ASCII folding. The executor's
tag-only NULL loop uses vector comparisons and addition. Its signed predicate
scan branches for the `Value` tag before accessing the payload. The numeric
match uses conditional selection and a mask test before adding the result.
[Parser assembly witness](parser-assembly.txt) · [Executor assembly witness](executor-assembly.txt)

## Metal placement

The private ordering kernel packs tagged BIGINT and NULL cells into one
reusable Metal buffer. A bitonic compute pass returns a stable permutation
of ordinals. Each sample verifies every ordinal against CPU comparison. The
benchmark also runs CPU radix with precomputed histograms and skipped uniform
passes. Warm times include packing, encoding, waiting and reading ordinals.
They isolate the ordering stage and leave projection, SQL work accounting and
result-row moves to the engine. Pipeline and buffer setup took 51.0 ms.

| Rows and distribution | CPU comparison | CPU radix | Metal |
| --- | ---: | ---: | ---: |
| 32,768, mixed | 3.396 ms | 0.751 ms | 0.994 ms |
| 65,536, mixed | 7.273 ms | 1.495 ms | 1.699 ms |
| 100,000, all valid | 11.554 ms | 1.215 ms | 2.953 ms |
| 100,000, mixed | 11.404 ms | 2.288 ms | 2.291 ms |

The mixed 100,000-row fixture gave Metal 11 wins in 21 radix pairs. All-valid
100,000 rows and both 32,768-row distributions gave Metal zero wins over radix.
The 100,000-row mixed Metal median includes 0.107 ms packing and 2.133 ms
encoding and waiting. The device interval of 1.366 ms is inside that wait.
Together with the [single-predicate experiment](../macos-kernels-local-2026-11-29/README.md),
the current evidence favors CPU SQL dispatch. Reusable resident batches and
fused compute with compact results need their own end-to-end workload.
[Ordering samples](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-branchless-local-2026-11-29/metal-bigint-order.jsonl)

## Verification

The reused native build tree passed all 50 Debug ASan/UBSan CTest entries,
seven TSan profile entries and the installed-package consumer. The external
engine at version 3.54.1 provided the independent SQL reference. Clang-tidy 23.1.5 passed the scoped
engine and instrumented build targets and the Objective-C++ ordering bridge.
The Metal ordering test verified 42 native dispatches and checked shape, type,
empty-input and ownership handling. Framework inspection placed the Metal
dependency on the experimental executable.

Clang source coverage produced 29 per-executable reports. The retained file
extracts cover the affected runtime components. Unsupported Metal hardware,
driver failures and resource exhaustion remain separate native cases.
The SQL and catalog fuzzers executed 10,000 inputs each. The snapshot fuzzer
executed 3,865 inputs within its 20-second limit. The harnesses used seed
475344 and fatal sanitizer settings and emitted no reproducer.

- [ASan/UBSan](asan-tests.log) · [TSan](tsan-tests.log) · [Installed consumer](install-consumer.log)
- [Formatting](format.log) · [Static analysis](analyze.log) · [Framework links](linked-frameworks.log)
- [Metal Release test](metal-release-test.log) · [Coverage](coverage.log) · [Source scope](coverage-files.json) · [Fuzzing](fuzz-summary.log)
