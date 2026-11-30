# Native verification of default parallel admission

## Scope and workload

The [admission model](../../../docs/spec/models/default-parallel-admission.md)
enables exact SELECT count scans, fixed-width projections, BIGINT filters,
grouped counts, consolidation range splitting, snapshot page discovery,
CRC32C and frame preparation by default. The paired Release probe selects an
explicit disabled control and the corresponding enabled schedule for each
operator. Eight participants match the automatic cap on the Apple M4 host,
which reports ten logical CPUs. Host macOS is 27.2.1 (26B131), native arm64,
with Apple Clang 21.0.0 (clang-2100.4.1.1) and SDK 27.2.

Each pair uses identical data and checks exact results across both modes.
Counts compare with an integer oracle. Consolidation, projection and filtering
check cells and encounter order. Snapshot preparation checks exact payload and
generation and compares both persisted superblock checksums with `core::crc32c`. The snapshot
timer stops at the first WAL resize request, so the data covers preparation
latency before synchronization and other durable I/O. Those cases stage one
changed byte per snapshot update. The dense WAL cases change one byte in each
page. They measure from the end of the WAL header write to the footer and
from commit start to the footer. These intervals include native frame writes.

The final integrated run retained 423 warmed pair observations in 47 groups
and 42 first-sample pairs. Warmed groups have nine pairs and alternate order.
The two dense WAL intervals share the same underlying commit. A first sample
includes pool startup when the owner has yet to admit qualifying work. The
table reports representative medians in microseconds.

| Warm workload | Disabled (µs) | Enabled (µs) |
| --- | ---: | ---: |
| Filtered count, 32,768 rows | 28.6 | 10.2 |
| Column count, 32,768 rows | 16.8 | 8.8 |
| Three-column fixed-width projection, 32,768 rows | 2,443.7 | 250.4 |
| Sparse-result BIGINT filter, 32,768 source rows | 104.6 | 61.5 |
| Grouped direct count, 32,768 members | 1,041.2 | 601.2 |
| Single BIGINT column consolidation, 32,770–32,778 rows | 330.2 | 294.4 |
| Single TEXT column consolidation, 32,770–32,778 rows | 1,521.5 | 1,124.6 |
| Snapshot checksum preparation, 4 MiB + 17 bytes | 418.8 | 258.7 |
| Snapshot page discovery preparation, 4 MiB + 17 bytes | 425.0 | 412.1 |
| Combined snapshot preparation, 4 MiB + 17 bytes | 434.7 | 240.0 |
| Combined snapshot preparation, 48 MiB + 17 bytes | 5,180.8 | 2,695.6 |
| Dense commit through the WAL footer boundary, 256 changed pages | 2,776.5 | 2,692.4 |

Below the final 32,768-row thresholds, warmed count and consolidation controls
used the serial work schedule and produced near-matching medians. At the scan
threshold, the single first-use filtered count measured 34.2 µs in the control
and 149.4 µs with pool startup. The first-use BIGINT consolidation pair there
measured 829.0 and 1,016.0 µs. The page comparison-only result was close to
parity at 16 MiB. Projection timing includes directly copying resolved columns
into their result rows. Counts and grouped results preserve SQL charging, and
storage preparation timings precede durable synchronization.

A single matched CTest comparison measured 16.20 seconds with one job and
13.37 seconds with two jobs. Both fixture schedules matched standalone
serial totals of 388 returned errors, 312 process cuts and 328 sampled prefix
cases. The CTest comparison includes formatting and supplemental witnesses.
[Fault shard observations](https://github.com/gipidevdor/GlifiStore/blob/4b20a3be1ef261df8da2787de67ec0ed3a6a5626/engineering/evidence/native-default-parallel-local-2026-11-30/fault-shard-timing.csv)

[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/4b20a3be1ef261df8da2787de67ec0ed3a6a5626/engineering/evidence/native-default-parallel-local-2026-11-30/default-parallel-paired.csv) · [Complete summary](https://github.com/gipidevdor/GlifiStore/blob/4b20a3be1ef261df8da2787de67ec0ed3a6a5626/engineering/evidence/native-default-parallel-local-2026-11-30/default-parallel-summary.txt) · [Probe source](default-parallel-probe.cpp)

## Reproduction

Run the Release probe from the checkout root. The scratch directory is used
for private copies of the input snapshots and the compiled executable.

```sh
evidence_dir=engineering/evidence/native-default-parallel-local-2026-11-30
task_scratch=$(mktemp -d "${TMPDIR%/}/glifistore-default-probe.XXXXXXXX")
cmake --preset release -G Ninja
cmake --build build --parallel 3 --target glifistore_fault_engine
xcrun clang++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
  -Iinclude -Isrc -DGLIFISTORE_VFS_FAULT_TESTING=1 \
  "$evidence_dir/default-parallel-probe.cpp" build/libglifistore_fault_engine.a \
  build/libglifistore_grammar.a build/libglifistore_foundation.a -pthread \
  -o "$task_scratch/probe"
"$task_scratch/probe" "$task_scratch" 8 9 all > "$task_scratch/paired.csv"
```

The default-open regression also exercises the public API without options,
compares a 32,768-row consolidated result with its pinned predecessor and
checks exact counts. Additional SQL witnesses compare DOUBLE bits, projected
order, window boundaries and the original projection diagnostics. Native
storage witnesses compare fault traces, persisted
main and WAL bytes, portable CRC32C and reopening against explicit one-worker
controls, including below-threshold, exact-threshold and busy paths. WAL
frame witnesses compare exact bytes and checksums across a complete window
and a short final frame, before the next write and after synchronization.

For fault scheduling, build `glifistore_fault_tests` in Release. Compare the
aggregate counters from its no-argument invocation to the sum of both shard
counters from `ctest --test-dir build -R '^fault$' -V --parallel 1` and
`ctest --test-dir build -R '^fault$' -V --parallel 2`.

## Native verification

The Release probe and the isolated verification used a detached worktree
based on `af0d1fec6478f5060110a758b9dbb62a63622e45` with the parallel changes
and their native tests applied. The changed C++ files were compared byte for
byte with the shared checkout. The source manifest pins the CMake
configuration used by these runs.

The initial default-admission run retained its
[ASan/UBSan log](asan-ubsan.log), [installed consumer log](installed-consumer.log)
and [ThreadSanitizer log](tsan.log). The
[initial shared policy diagnostic](shared-policy-block.log) records the
converter include that required isolation in that run. The shared checkout
later passed the scoped C++23 source policy. Before handoff, the shared
formatting check reported further v3 draft edits.

The extension passed [51 ASan/UBSan tests](extension-asan-ubsan.log),
the [installed consumer](extension-installed-consumer.log) and
[nine ThreadSanitizer tests](extension-tsan.log).

A subsequent snapshot included the concurrent v3 changes and used the same
isolated build tree. The pinned formatter ran on that copy before verification.
It passed [57 ASan/UBSan tests](integration-asan-ubsan.log) and the
[installed consumer](integration-installed-consumer.log).
