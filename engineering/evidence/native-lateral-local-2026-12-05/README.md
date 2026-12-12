# Correlated LATERAL native verification

The historical campaign links to immutable observations in the measured revision.

GFS-EVID-NATIVE-LATERAL-20261205 covers GFS-SQL-001, GFS-SQL-VERIFY-001 and
GFS-TX-TABLE-001. Observations ran on Apple M4 arm64, macOS 27.2.1 (26B131),
SDK 27.2, Apple Clang 21.0.0 (clang-2100.4.1.1), CMake 4.5.1 and Ninja 1.13.2.
Checkout source provenance starts at revision
0e341d395f8a9ef6a1cbd41b66510851438b9e2b and includes the local changes in the
[source manifest](SOURCE_SHA256SUMS).

## Native Release query observations

The paired prior is the complete generic LATERAL executor captured before its
BIGINT optimizations. Each process runs one warmed in-memory workload with one
worker. Fixture setup and the cold query are timed separately. The query
constructs its complete result inside the timing boundary. Every result is
checked afterward against an independent enumeration of ordered typed rows.
Five fresh process pairs per workload alternate version order. The table
shows medians of the process medians in microseconds and the median of paired
warm speedups.
[Raw query observations](https://github.com/gipidevdor/GlifiStore/blob/c1ca723b68ca4cdd66ef6e0628f6855620498768/engineering/evidence/native-lateral-local-2026-12-05/raw.jsonl) · [Complete summary](https://github.com/gipidevdor/GlifiStore/blob/c1ca723b68ca4cdd66ef6e0628f6855620498768/engineering/evidence/native-lateral-local-2026-12-05/summary.csv)

| Workload | Left × right rows | Prior warm (µs) | Accepted warm (µs) | Paired speedup |
| --- | ---: | ---: | ---: | ---: |
| Monotone packed lookup, one match per probe | 512 × 1024 | 54,472 | 205.5 | 264.8× |
| Monotone packed lookup, no matches | 512 × 1025 | 53,923 | 124.5 | 433.0× |
| Inverted packed keys, 2,056 matches | 64 × 257 | 2,259.5 | 414.7 | 5.46× |
| Packed mask, one match per probe | 8 × 2049 | 1,706.0 | 10.75 | 157.4× |
| Packed mask, no matches | 8 × 2049 | 1,707.0 | 10.04 | 172.3× |
| Existing primary key with correlated key | 512 × 1024 | 54,442 | 170.6 | 320.4× |
| Empty outer input | 0 × 1024 | 3.29 | 3.21 | 1.03× |
| Empty right input | 64 × 0 | 16.33 | 18.71 | 0.89× |

Against the same optimized source with the scalar mask substituted, explicit
NEON measures 1.174× and 1.155× on the two 8 × 2049 packed queries. The
12 × 131 tail and 8 × 16 admission boundary measure 0.990× and 0.988×,
respectively, with differences under 0.13 µs. The 8 × 15 neighboring scalar
case measures 7.88 µs, and the 8 × 16 accepted case measures 6.79 µs. The
complete summary also records short, wide, nullable and fragmented inputs,
cold queries, setup and whole-process peak RSS. The empty-right median
increases by 2.37 µs. Every workload remains within 0.10 MiB of the prior
median peak RSS.

## Integrated native correctness

The ASan/UBSan profile passed all 87 CTest entries, including the independent
packed mask oracle, lateral typing and scoping, LEFT NULL extension after ON
rejection, dependencies through skipped operands, and work and output limits.
The standalone installed consumer passed. The separate ThreadSanitizer profile
passed all 13 CTest entries, including relational integration and writer
conflicts.

- [Sanitizer tests](verify-tests.log) and [command](verify-tests.log.command)
- [Installed consumer](verify-consumer.log) and [command](verify-consumer.log.command)
- [ThreadSanitizer tests](races-tests.log) and [command](races-tests.log.command)

## Standalone mask observations

These isolated kernel timings use 4,096 calls per sample with independently
enumerated bits and five alternating fresh process pairs per workload. The
full aligned sparse and dense inputs both measure 20.61 ns scalar and
10.68–10.69 ns NEON per mask (1.93× paired). The 63-value unaligned control
measures 18.22 ns and 11.17 ns per mask (1.63× paired). The seven-value tail
measures 5.77 ns and 5.32 ns. [Raw mask observations](https://github.com/gipidevdor/GlifiStore/blob/c1ca723b68ca4cdd66ef6e0628f6855620498768/engineering/evidence/native-lateral-local-2026-12-05/kernel-raw.jsonl) · [Kernel summary](https://github.com/gipidevdor/GlifiStore/blob/c1ca723b68ca4cdd66ef6e0628f6855620498768/engineering/evidence/native-lateral-local-2026-12-05/kernel-summary.csv)

The [native integration test](../../../tests/relational_integration_tests.cpp)
also checks every mask extent through 64 cells at two alignments and five
signed keys. It exercises every position using a single match and checks the
all-matching and no-matching masks. Its SQL witnesses cover independent
expected results for duplicate, nullable and missing keys, the packed partial
block, both checked index shapes, the decisive FETCH prefix and the exact
shared-work rejection boundary.

## Source and replay

See [measured input digests](MEASURED_INPUT_SHA256SUMS),
[compiler digest](COMPILER_SHA256SUMS) and [linked executor objects](executor-linkage.txt).
Every query binary supplies one executor object and the same packed mask
object to the common engine, storage, grammar and foundation archives. The
prior executor object was extracted from its native Release engine archive.
The accepted executor and scalar control were compiled with the same Release
flags. The scalar control changes one match call. The exact
prior source is recoverable by reversing [the optimization patch](prior-to-candidate.patch).
[The scalar patch](neon-to-packed-scalar.patch) recovers the mask control.
Both recovered source files were compared bytewise with the measured inputs.

Run a native Release build, then copy probe.cpp, kernel.cpp, run.py,
run_kernel.py and both patches into a fresh scratch directory. In that
directory set the repo variable to the checkout path and point the engine
and common archive inputs to its Release build.

    patch -R -o prior-executor.cpp "$repo/src/execution/executor.cpp" prior-to-candidate.patch
    patch -o packed-scalar-executor.cpp "$repo/src/execution/executor.cpp" neon-to-packed-scalar.patch
    cp "$repo/src/execution/executor.cpp" candidate-executor.cpp
    cp "$repo/src/platform/packed_bigint_match.cpp" packed-bigint-match.cpp
    cp "$repo/build/libglifistore_engine.a" candidate-engine.a
    cp "$repo/build/libglifistore_storage.a" "$repo/build/libglifistore_grammar.a" \
        "$repo/build/libglifistore_foundation.a" .

    for source in prior-executor candidate-executor packed-scalar-executor packed-bigint-match probe kernel; do
        /usr/bin/c++ -I"$repo/src" -I"$repo/include" -O3 -DNDEBUG -std=c++23 -arch arm64 \
            -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
            -c "$source.cpp" -o "$source.o"
    done
    for version in prior candidate packed-scalar; do
        /usr/bin/c++ -arch arm64 -Wl,-map,"probe-$version.map" -o "probe-$version" probe.o \
            "$version-executor.o" packed-bigint-match.o candidate-engine.a libglifistore_storage.a \
            libglifistore_grammar.a libglifistore_foundation.a -framework CoreFoundation
    done
    /usr/bin/c++ -arch arm64 -o kernel kernel.o packed-bigint-match.o
    python3 run.py
    python3 run_kernel.py

These observations cover the admitted workload shapes and native target.
Broader performance, other layouts and SQL:2023 qualification remain open.
