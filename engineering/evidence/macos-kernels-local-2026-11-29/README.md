# Native macOS lexer, COUNT and Metal measurements

Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0, C++23,
CMake 4.5.0 and Ninja. Timing builds used Release `-O3 -DNDEBUG` with the
standard target settings. [Measured source hashes](SOURCE_SHA256SUMS)

## Paired benchmark method

The [development guide](../../../docs/development/macos-optimization.md) gives
the exact benchmark targets and invocations. Fixtures construct their inputs
before timed operations. Reference and selected order alternate by pair. The
timings report descriptive medians on this machine and fixture set.

- The quote benchmark uses nine pairs per fixture. Each timed sample repeats
  tokenization of a verified `SELECT` containing one literal. Independent token
  expectations cover kinds, text and byte offsets. The reference uses the
  byte-at-a-time lexer. Some fixtures use doubled quotes or append a comment
  after a short token. [Quote samples](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-kernels-local-2026-11-29/sql-quotes.jsonl)
- The COUNT benchmark uses 21 process pairs for `count_text`, with 32,768 base
  rows and 17 delta rows, eight columns and NULL in every eleventh body value.
  The reference executable relinks the same CMake-built benchmark and libraries
  with just the engine archive's `executor.cpp.o` replaced. Compile the baseline
  file with the same `glifistore_engine` command in `compile_commands.json`;
  replace the member with `ar -r` and rerun the Ninja link command with that
  archive. Retrieve the baseline source with `git show 5f30a9300c49d8e959582af46eedc56b425b400e:src/execution/executor.cpp`.
  Its SHA-256 is `efb50bcdeedf3602010384b7194efb6389f82f27675818823aa737afff310003`.
  The measured interval excludes parsing, fixture construction and result
  verification. [COUNT samples](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-kernels-local-2026-11-29/column-count.csv)
- The Metal benchmark uses 21 warm pairs per size and validity mode on packed
  BIGINT values. Every dispatch must run on the GPU and match the complete CPU
  mask. The timing includes host copies, command submission and synchronous
  completion. Apple Clang auto-vectorizes the portable CPU reference. The
  runtime shader and pipeline initialization are recorded once separately.
  [Metal samples](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-kernels-local-2026-11-29/metal-bigint.jsonl)

| Tokenized literal | Bytewise median | Selected NEON median |
| --- | ---: | ---: |
| 8 B | 147.9 ns | 152.7 ns |
| 256 B | 284.4 ns | 151.8 ns |
| 4 KiB | 2.159 µs | 0.224 µs |
| 4 KiB, dense doubled delimiters | 2.120 µs | 2.129 µs |
| 64 KiB | 31.653 µs | 1.263 µs |

The column count median fell from 501.3 to 34.5 µs on the matched fixture.
At 100,000 rows with validity bytes, the CPU and Metal medians were 15.8 and
304.2 µs respectively, plus 58.2 ms to open the GPU context in this process.
The warm GPU path was slower even before accounting for packing the engine's
tagged `Value` objects. Metal remains an opt-in development experiment.
[Summary](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-kernels-local-2026-11-29/performance-summary.json)

## Branch counters

An independent Instruments process pair repeated `COUNT(body)` 5,000 times on
the same fixture. The sum of exported `discarded_cond_branch` rows was 14,953,598
for the reference and 47,758 for the specialization. These are whole-process
totals including setup and verification. The aggregate scan source was identical
to the timing build, with the equivalent expression-depth guard spelled as a
literal in the counter build. The optimized machine code uses vector compare
and accumulation for the base and conditional increment for scalar NULL tests.
The trace uses one recording per variant. It does not attribute every event to
the scan or establish performance across other query or data distributions.
[Counter configuration and summary](https://github.com/gipidevdor/GlifiStore/blob/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-kernels-local-2026-11-29/branch-counters-summary.json)

## Historical results in Git

The original measurements are available at the archived revision.
[Archived measurements](https://github.com/gipidevdor/GlifiStore/tree/5debe995e08dc80294737045a0d88bc66ceba2c6/engineering/evidence/macos-kernels-local-2026-11-29)

## Native verification

The same build tree ran Debug ASan/UBSan with Metal and the external reference engine, version 3.54.1, enabled,
then ran separate TSan, scoped static analysis and source coverage. All 46
ASan/UBSan CTest entries and seven concurrency-profile CTest entries passed.
The installed CMake consumer passed. The Metal test verified 100 executions
on the GPU and the deterministic capacity fallback. `otool -L` confirmed the
framework dependency on the experimental test. Clang-tidy 23.1.5 passed the
ordinary and fault-engine source targets and the enabled Objective-C++ bridge.
The explicit debug assertion in the row resolver records the pre-existing
invariant that distinguishes base-column and delta row access.

Coverage collected 25 executable reports. In the SQL test, all eight compiled
branch outcomes of the native scan ran. The backend flag is exercised by the
Release benchmark. The Metal unit exercised 43 of 60 branch outcomes. GPU
driver failure, unavailable-device and resource exhaustion transitions remain
open for native failure injection. Compile-time scalar fallback was verified
by rebuilding the quote scanner with `-U__ARM_NEON` on the same machine.

The SQL frontend fuzzer ran 10,000 inputs with Homebrew Clang 23.1.5 and fatal
ASan/UBSan. Bounds were 4,096 bytes per input, 20 seconds total, two seconds per
input, seed 475344 and a 512 MiB RSS limit. No reproducer was emitted.

- [ASan/UBSan](asan-tests.log) · [TSan](tsan-tests.log) · [Installed consumer](install-consumer.log)
- [Formatting](format.log) · [Static analysis](analyze-final.log) · [Framework links](linked-frameworks.log) · [Forced scalar fallback](fallback.log)
- [Coverage](coverage.log) · [Relevant per-executable source metrics](coverage-files.json) · [SQL frontend fuzzing](fuzz-sql-frontend.log)
