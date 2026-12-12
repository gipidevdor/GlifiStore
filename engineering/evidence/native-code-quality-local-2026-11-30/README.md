# Native code quality and performance

Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0,
C++23, CMake 4.5.0 and Ninja. Correctness runs use Debug with fatal
ASan/UBSan, experimental Metal, and an optional SQL reference engine.
Performance runs use native Release without sanitizer instrumentation.
[Source hashes](SOURCE_SHA256SUMS)

## Ordered WAL checksum

The private accumulator now uses the existing storage CRC32C backend for the
exact stored v3 header and frames. The hardware-selected route matched the
portable accumulator at each trial. An independent bitwise reference covers
empty updates, byte alignment and intermediate checksums. Complete v3 file and
wire tests check compatibility with independently produced WAL bytes.

| Frames per checksum | Portable median | Selected median | Median paired speedup |
| ---: | ---: | ---: | ---: |
| 1 | 59.27 µs | 2.95 µs | 20.06× |
| 32 | 1.886 ms | 0.094 ms | 19.95× |
| 256 | 15.095 ms | 0.756 ms | 19.96× |

The native benchmark uses deterministic changing headers and an intentionally
unaligned frame span. Three fresh processes each execute seven paired samples
per shape with alternating route order and one warm-up per route and sample.
Each sample processes 1,024 frames and compares every checksum against its
reference value. The selected route won all 63 pairs. Disassembly shows
`crc32cx` and `crc32cb`. These timings cover the ordered checksum computation.
The fixtures do not transfer pages or synchronize files.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/0d7c5285f4c79ed12c1c2216e08e3dd48d54d3a6/engineering/evidence/native-code-quality-local-2026-11-30/ordered-wal-crc.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/0d7c5285f4c79ed12c1c2216e08e3dd48d54d3a6/engineering/evidence/native-code-quality-local-2026-11-30/performance-summary.json) · [Disassembly](crc-assembly.log)

## Publication

An empty retired list skips collection before touching any hazard slot. The
native probe ran nine fresh paired processes per route. Each process timed
400,000 prepare-and-publish cycles, verified the final generation and checked
that no retired nodes remained. The median fell from 292.5 to 192.9 ns per
cycle. All nine pairs favored the optimized route. The probe has a single
publisher and no concurrent readers. [Paired observations](https://github.com/gipidevdor/GlifiStore/blob/0d7c5285f4c79ed12c1c2216e08e3dd48d54d3a6/engineering/evidence/native-code-quality-local-2026-11-30/publication.csv) · [Probe](publication-probe.cpp)

## SQL shape diagnostics

The frontend rejects expression trees taller than 128 before attaching the
extra node. A native pre-change parser failed that regression. The SQL engine
computes the expanded projection width before allocating output metadata.
The capacity test requests 2.56 million projections through a short statement
and verifies early limit rejection. Legal stars use schema ordinals and retain
projection order, grouping rules, parameter binding and owned result cells.
[Operational model](../../../docs/spec/models/sql-shape-admission.md) · [Regression witness](sql-shape-correctness.log)

A three-pair Debug ASan/UBSan diagnostic changed only the executor. Each run
checked all 20,000 cells of the admitted projection or the exact error of a
320,000-projection request. The admitted query's median elapsed time moved
from 226.7 to 25.6 ms and the process peak from 133,660,672 to 61,718,528 bytes.
The rejected query moved from 546.7 to 0.397 ms. These observations include
sanitizer overhead. Peak memory includes fixture preparation.
[Diagnostic observations and build procedure](https://github.com/gipidevdor/GlifiStore/blob/0d7c5285f4c79ed12c1c2216e08e3dd48d54d3a6/engineering/evidence/native-code-quality-local-2026-11-30/sql-shape-native.log) · [Probe](sql-shape-probe.cpp)

## Storage and parameter regressions

The v3 recovery benchmark compares a single pre-apply scan and direct
append-frame lookups with the earlier extra scan and binary search. The final route also
uses native ordered CRC, so the whole-open comparison includes both changes.
Each fresh process seeds the same complete WAL before timing and verifies
the entire target main and empty WAL after reopening. The timed interval
includes recovery transfers and synchronization.

| WAL frames | Earlier median | Final median | Median paired reduction |
| ---: | ---: | ---: | ---: |
| 128 | 28.080 ms | 17.437 ms | 33.61% |
| 1,024 | 114.089 ms | 47.626 ms | 57.99% |

The final route won all nine alternating-order pairs for each size. These
fixtures time the v3 file owner independently of SQL. All 36 runs reproduced
the exact target bytes. [Paired observations](https://github.com/gipidevdor/GlifiStore/blob/0d7c5285f4c79ed12c1c2216e08e3dd48d54d3a6/engineering/evidence/native-code-quality-local-2026-11-30/recovery-paired.csv) · [Probe](recovery-probe.cpp) · [Build and baseline reconstruction](recovery-build-commands.txt)

The v2 file owner now binds the WAL parent directory before replay or writable
admission, including on retry against an existing empty sidecar. Returned
directory sync failures preserve the main and prevent a new writer. The
regression reproduced the erroneous successful retry with the pre-change owner.
[ADR 0025](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0025-v2-wal-namespace-admission.md) · [Retry witness](v2-wal-retry-check.log)

Both public C++ execute adapters now accept their declared integral types,
including numeric character values, and check the BIGINT range before
narrowing. A rejected argument leaves previously staged rows and their
isolation intact. Tests cover the extrema, unsigned overflow and the
independent BOOLEAN overload. [Client semantics](../../../docs/spec/client-semantics-v1.md)

## Verification

All 55 native CTest entries passed with fatal ASan/UBSan, including Metal,
the v2 fault matrix and the v3 fixture with fifteen commit failures and both
creation-directory failures. The installed consumer passed. Scoped TSan
covered immutable publication. Clang-tidy checked 34 owned translation units
and rechecked the affected production paths after the final changes. The
portable checksum adapter separately passed ASan/UBSan with the CRC compiler
macro disabled. The pinned formatter, workflow inventory and documentation
checks passed. Physical durability and target qualification remain open.
[Native suite](final-asan-tests.log) · [Fault witnesses](fault-witness.log) · [Installed consumer](final-install.log) · [TSan](publication-tsan.log) · [Portable CRC](portable-crc.log) · [Analysis](analysis-initial.log) · [Final analysis](analysis-final.log)

## Reproduction

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF -DGLIFISTORE_BENCHMARKS=ON
cmake --build build --target glifistore_storage_byte_checks_benchmark
build/glifistore_storage_byte_checks_benchmark --wal-crc
```

For the publication probe, extract the original
`include/glifistore/concurrency/immutable_publication.hpp` from commit
`e5c398e4c01c0708f2ace8dc78f9c85cf55521b8` into a scratch include tree. Compile the
probe with `c++ -std=c++23 -O3 -DNDEBUG` and the scratch include tree before the
project's `include` for the baseline. Compile with the project `include`
alone for the optimized route. Warm both executables once before collecting
fresh pairs, alternating which route runs first.
