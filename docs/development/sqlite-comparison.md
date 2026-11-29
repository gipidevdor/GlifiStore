# Bounded comparison with SQLite

This opt-in C++23 tool measures the current shared SQL subset against the SQLite
library actually installed on the host. It implements the prior
[comparison model](../spec/models/sqlite-comparison.md), under the
[SQLite capacity/performance targets](../spec/sqlite-baseline.md). It does not establish
SQLite feature parity, production capacity, equivalent physical durability or a
universal speed advantage.

## Build

SQLite development headers and a linkable library must already be installed.
SQLite is linked only into this development executable; the GlifiStore libraries
and CLI gain no SQLite runtime dependency. Configuration does not download it.

From the repository root, reuse the normal build tree:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DGLIFISTORE_SQLITE_COMPARISON=ON -DGLIFISTORE_SANITIZERS=OFF \
  -DGLIFISTORE_THREAD_SANITIZER=OFF -DGLIFISTORE_COVERAGE=OFF \
  -DGLIFISTORE_FUZZING=OFF -DGLIFISTORE_STATIC_ANALYSIS=OFF
cmake --build build --target glifistore_sqlite_comparison --parallel 3
build/glifistore_sqlite_comparison --rows 1000 --samples 3 --mode memory
```

Use `SQLite3_INCLUDE_DIR` and `SQLite3_LIBRARY` to select an explicit installed
reference library if CMake finds a different one. The output records runtime and
header versions, SQLite source ID and compile options; do not substitute a version
inferred from the `sqlite3` command-line program. Instrumented and nonoptimized
configurations remain useful correctness runs and are marked in the output.
Only optimized, uninstrumented samples can support performance review.
Eligibility also requires the compiler's optimization indicator and screens the
recorded flags for instrumentation. This is conservative on compilers without
that indicator and cannot inspect hidden response files or every toolchain flag;
review the retained compile commands before making a performance claim.

`BUILD_TESTING=ON` adds `sqlite_comparison_smoke`, a 17-row in-memory agreement
check. Build the comparison target before running that test:

```sh
ctest --test-dir build -R '^sqlite_comparison_smoke$' --output-on-failure --no-tests=error
```

The `comparison` label also runs the point UPDATE in memory and on disk with
exact row verification. The file check owns its scratch directory within the
build tree.

The native macOS sanitizer CI job enables the comparison and runs this correctness
check with the installed system SQLite. Its instrumented timings are not
performance evidence. Ordinary developer presets keep the optional dependency off.

## Workload and measurements

Each sample creates a fresh table with two non-null BIGINT columns, `id` and
`value`, without an index or primary key. IDs are `1..rows`; values are
`id % 997 - 498`. Closed-form integer count and sum oracles are independent of
both engines. Data and SQL batches are prepared once outside measured intervals.
The same bound values and INSERT text are used for both backends. Batches contain
at most 128 rows. Each batch is parsed anew: SQLite prepares, binds, executes and
finalizes each statement rather than retaining prepared statements across batches.
This deliberately measures the shared end-to-end API path; a separately modeled
SQLite prepared-statement-reuse workload could perform differently.

- `bulk_insert` measures transaction begin, all batch calls and successful commit.
  File-mode SQLite additionally completes a checked `TRUNCATE` checkpoint inside
  this interval. GlifiStore uses its normal commit/checkpoint/WAL-retirement path.
- `aggregate` measures parsing, executing and materializing
  `SELECT COUNT(*) AS n, SUM(value) AS total, SUM(id) AS ids FROM samples`.
  Exact type/value validation is outside the timer.

Schema setup, dataset construction, configuration collection, correctness checks,
file reopen checks and cleanup are outside measured intervals. Backend order
alternates between samples. There is no background work under the program's
ownership; GlifiStore uses one worker and both parallel options remain disabled.
The aggregate result is checked before a backend/sample is accepted. File mode
also closes, reopens and rechecks committed values before reporting success.

Rows are bounded to `1..100000`, default `1000`. Samples are odd `1..9`, default
`3`. These are experiment admission controls, not an increase in engine capacity.
The two-column dataset remains below existing row, global-cell, serialized-byte,
SQL-node and parameter bounds. Invalid, repeated or overflowing arguments fail
before any database or directory is created.

## File mode

File measurements require an existing explicit scratch parent:

```sh
mkdir -p build/sqlite-comparison-scratch
build/glifistore_sqlite_comparison --rows 1000 --samples 3 --mode file \
  --directory "$PWD/build/sqlite-comparison-scratch"
```

The tool exclusively creates and owns one child directory, closes all handles
before deleting generated files, and removes that child after success. Existing
parent contents are preserved. Error paths attempt the same limited cleanup;
explicit cleanup errors produce nonzero exit status. Do not use application
databases as benchmark inputs.

SQLite requests WAL, `synchronous=FULL`, `fullfsync=ON`,
`checkpoint_fullfsync=ON` and disabled automatic WAL checkpoints. The tool reads
back every setting and rejects an unavailable/mismatched configuration. It uses
the documented [TRUNCATE checkpoint](https://www.sqlite.org/c3ref/wal_checkpoint_v2.html)
to retire the SQLite WAL before insertion timing ends. The
[SQLite PRAGMA contract](https://www.sqlite.org/pragma.html) describes these settings;
setting readback does not qualify a filesystem/device or prove physical durability
equivalent to GlifiStore's protocol. File and memory results are separate populations.

## Point UPDATE

Use `--workload point-update` to select the integer primary-key fixture.
Each backend seeds the same rows outside timing, then updates key `1` from
`-497` to `-496`. Verification checks every returned key and value, after
closing and reopening in file mode.

```sh
build/glifistore_sqlite_comparison --workload point-update --rows 10000 --samples 5 --mode file \
  --directory "$PWD/build/sqlite-comparison-scratch"
```

`point_prepare_ns` covers transaction begin and bound UPDATE execution.
`point_commit_ns` covers the respective native COMMIT. GlifiStore completes
publication and WAL retirement within COMMIT. SQLite then runs its separately
timed `TRUNCATE` checkpoint, recorded in `point_checkpoint_ns`.
`point_commit_and_checkpoint_ns` adds the two measured SQLite intervals or
gives the inclusive GlifiStore COMMIT duration. The file-mode commit-only
summary reports both medians and sets its comparison ratio to null. Compare
the inclusive intervals for commit through WAL retirement.

`wal_bytes_after_commit` records the live file extent after COMMIT and before
the separate SQLite checkpoint. The checkpoint and WAL size are null where
inapplicable. File extents measure storage state at observation boundaries.
Individual sync latency and the amount written require separate instrumentation.

## JSONL and retained evidence

Output is JSON Lines, format version 1: a configuration record, two verified raw
backend sample records per pair and separate workload summaries. Raw durations
are integer nanoseconds from a monotonic clock. Summaries report min/median/max
and `sqlite_median_ns / glifistore_median_ns`; a value above one means GlifiStore
was faster in that population. A zero clock interval produces a null ratio.
No automatic success threshold or 5x claim follows from printing a ratio.

Configuration records include effective SQLite runtime limits, compile options,
PRAGMAs and versions; GlifiStore limits/options; compiler/CMake/system/processor;
configuration flags; instrumentation; and configure-time Git revision/dirty state.
This is not a complete source identity: retain exact source hashes and
`compile_commands.json`, plus OS/SDK, CPU, filesystem, storage device, command line
and competing-workload observations with any performance evidence. Reconfigure
after source/flag changes so configure-time metadata is current.

The executable does not report backend RSS: same-process peak RSS accumulates
across backend order and cannot establish each backend's independent peak. Small
sample counts support descriptive observations, not confidence intervals, p95,
steady-state throughput, all workloads, arbitrary database sizes or release gates.
Its capacity targets remain planned until their separate acceptance evidence exists.
