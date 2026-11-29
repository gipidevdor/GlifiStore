# Native SQL latency and process peak RSS

This compares a pre-change workspace snapshot based on `915e559` with the
borrowed SELECT and count-only catalog validation changes. Both probes used the
same source and native Release flags on macOS 27.2.1 (26B131) arm64, Apple M4,
SDK 27.2, Apple Clang 21.0.0, CMake 4.5.0 and Ninja 1.13.2. The pre-change
snapshot includes the previously developed opt-in parallel executor. Reference
and candidate SELECT probes use the ordinary serial entry configuration.
Source identity and effective configuration are recorded in the accompanying
manifests and logs. [Environment](environment.log) ·
[Reference flags](reference-flags.log) · [Candidate flags](candidate-flags.log) ·
[Reference sources](REFERENCE_SOURCE_SHA256SUMS) · [Candidate sources](SOURCE_SHA256SUMS)

## Measurements

Each of five alternating pairs per workload uses a fresh process. The probe
checks exact typed answers and output shape. `/usr/bin/time -l` reports the
whole process's maximum resident set size in bytes. It includes preparation,
runtime, execution and verification. Steady-clock timing excludes preparation
and verification. The SELECT timer begins after parsing. The UPDATE timer
includes public execution and in-memory commit. [Raw samples](native-rss.csv)

| Workload | Reference latency | Candidate latency | Reference peak RSS | Candidate peak RSS |
| --- | ---: | ---: | ---: | ---: |
| Fixture without a query | — | — | 21.16 MiB | 21.19 MiB |
| Global `COUNT(*)` | 8.460 ms | 0.008 ms | 42.31 MiB | 21.30 MiB |
| Filtered `COUNT` and `SUM` | 12.103 ms | 3.946 ms | 41.77 MiB | 21.55 MiB |
| Filtered `OFFSET` / `FETCH` page | 9.519 ms | 1.378 ms | 41.55 MiB | 21.33 MiB |
| In-memory `UPDATE` and commit | 0.688 ms | 0.231 ms | 20.89 MiB | 14.86 MiB |

Values are medians rounded for display. The SELECT fixture has 32,768 base rows,
17 delta rows and eight columns, including unused 256-byte TEXT. The UPDATE
fixture has 16 rows with 256 KiB of TEXT per row. These measurements cover one
machine and the listed workloads. Result ownership, grouping, sorting and
private write candidates can still require memory proportional to their input.
The explicit parallel copy keeps a separate materialization path.

## Reproduction

Use the same native C++23 toolchain and copy `benchmarks/select_rss.cpp` and its
CMake target to the reference source snapshot. Reuse one scratch build tree
with `cmake --fresh` when switching source trees. Build
`glifistore_select_rss_benchmark` in Release with `GLIFISTORE_BENCHMARKS=ON` and
both sanitizers disabled. Preserve the reference and candidate executables in
scratch while sampling. Run `/usr/bin/time -l <probe> <workload>` for `fixture`,
`count`, `aggregate`, `page` or `memory_update`. Alternate which executable runs
first, and require a successful verified result from each process. See the
[benchmark contract](../../../docs/spec/models/select-rss-benchmark.md).

## Correctness checks

- All 26 checks passed in the native Debug build with ASan and UBSan. The
  catalog and engine suites covered mixed base and delta data, NULL grouping,
  retained values, byte-limit and diagnostic parity, and the exact
  ten-million-unit aggregate budget. [ASan/UBSan](asan-tests.log)
- Five focused tests passed in the separate ThreadSanitizer configuration.
  They include the concurrent engine, admission, publication and consolidation
  witnesses. [ThreadSanitizer](tsan-tests.log)
- The installed CMake consumer and pinned clang-format checks passed.
  [Installed consumer](install-consumer.log) · [Formatting](format.log)
