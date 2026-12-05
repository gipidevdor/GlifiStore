# Bounded comparison with an independent reference

This opt-in C++23 tool measures the current shared SQL subset against an
independent reference library installed on the host. It implements the prior
[comparison model](../spec/models/reference-comparison.md), under the
[capacity/performance targets](../spec/capacity-performance-targets.md). It does
not establish complete feature parity, production capacity, equivalent physical
durability or a universal speed advantage.

## Build and execution

Install the development headers and library for the independent reference engine.
Enable the optional comparison in the CMake cache and build its development
executable in the normal reusable build tree. The selected library is linked only
into the comparison executables. The database engine and installed package remain
independent.
Configuration does not download the dependency. Use the dependency-specific header
and library cache entries when an explicit installation must be selected.

With `BUILD_TESTING=ON`, the `comparison` CTest label selects the small correctness
checks, including point UPDATE in memory and on disk:

```sh
ctest --test-dir build -L comparison --output-on-failure --no-tests=error
```

The executable accepts `--rows`, `--samples`, `--mode` and `--directory`.
The default memory experiment uses 1000 rows and three samples. File mode requires
an existing scratch parent. The native sanitizer CI job runs the comparison as a
correctness check; instrumented timings do not support performance claims.
Only optimized, uninstrumented samples are eligible for performance review.
Review retained compile commands, configuration and source identity before
accepting measurements; compiler indicators cannot detect every toolchain flag.

## Scale comparison

With the optional comparison enabled, explicitly build `glifistore_reference_scale`
in Release. The scale driver controls process order and contrasts GlifiStore with
and without consolidation and the reference engine. It records query latency,
process RSS, durability phases and exact admission outcomes. One-table and
client-partitioned layouts have separate result series.
See the [scale model](../spec/models/native-reference-scale.md) and the
[campaign with commands and results](../../engineering/evidence/native-reference-scale-local-2026-12-05/README.md).

That campaign records the limits of its original source. See the [default V2
capacity witness](../../engineering/evidence/native-default-v2-capacity-local-2026-12-05/README.md)
for the subsequent single-file, million-row SQL verification.

## Workload and measurements

Each sample creates a fresh table with two non-null BIGINT columns, `id` and
`value`, without an index or primary key. IDs are `1..rows`; values are
`id % 997 - 498`. Closed-form integer count and sum oracles are independent of
both engines. Data and SQL batches are prepared once outside measured intervals.
The same bound values and INSERT text are used for both backends. Batches contain
at most 128 rows. Each batch is parsed anew: the reference engine prepares, binds,
executes and finalizes each statement rather than retaining prepared statements
across batches.
This deliberately measures the shared end-to-end API path; a separately modeled
reference workload with prepared-statement reuse could perform differently.

- `bulk_insert` measures transaction begin, all batch calls and successful commit.
  In file mode, the reference engine additionally completes a checked `TRUNCATE`
  checkpoint inside this interval. GlifiStore uses its normal commit/checkpoint/WAL-retirement path.
- `aggregate` measures parsing, executing and materializing
  `SELECT COUNT(*) AS n, SUM(value) AS total, SUM(id) AS ids FROM samples`.
  Exact type/value validation is outside the timer.

Schema setup, dataset construction, configuration collection, correctness checks,
file reopen checks and cleanup are outside measured intervals. Backend order
alternates between samples. There is no background work under the program's
ownership; GlifiStore uses one participant. The opt-in materialization and
catalog-wide consolidation options remain disabled in the stock comparison.
The aggregate result is checked before a backend/sample is accepted. File mode
also closes, reopens and rechecks committed values before reporting success.

Rows are bounded to `1..100000`, default `1000`. Samples are odd `1..9`, default
`3`. These are experiment admission controls, not an increase in engine capacity.
The two-column dataset remains below existing row, global-cell, serialized-byte,
SQL-node and parameter bounds. Invalid, repeated or overflowing arguments fail
before any database or directory is created.

## File mode

File measurements require an existing explicit scratch parent.

The tool exclusively creates and owns one child directory, closes all handles
before deleting generated files, and removes that child after success. Existing
parent contents are preserved. Error paths attempt the same limited cleanup;
explicit cleanup errors produce nonzero exit status. Do not use application
databases as benchmark inputs.

The reference engine requests WAL, `synchronous=FULL`, `fullfsync=ON`,
`checkpoint_fullfsync=ON` and disabled automatic WAL checkpoints. The tool reads
back every setting and rejects an unavailable/mismatched configuration. It uses
a `TRUNCATE` checkpoint to retire the reference WAL before insertion timing ends.
These settings follow the reference library's PRAGMA contract. Setting readback
does not qualify a filesystem/device or prove physical durability equivalent to
GlifiStore's protocol. File and memory results are separate populations.

## Point UPDATE

Use `--workload point-update` to select the integer primary-key fixture.
Each backend seeds the same rows outside timing, then updates key `1` from
`-497` to `-496`. Verification checks every returned key and value, after
closing and reopening in file mode.

`point_prepare_ns` covers transaction begin and bound UPDATE execution.
`point_commit_ns` covers the respective native COMMIT. GlifiStore completes
publication and WAL retirement within COMMIT. The reference engine then runs its
separately timed `TRUNCATE` checkpoint, recorded in `point_checkpoint_ns`.
`point_commit_and_checkpoint_ns` adds the two measured reference intervals or
gives the inclusive GlifiStore COMMIT duration. The file-mode commit-only
summary reports both medians and sets its comparison ratio to null. Compare
the inclusive intervals for commit through WAL retirement.

`wal_bytes_after_commit` records the live file extent after COMMIT and before
the separate reference checkpoint. The checkpoint and WAL size are null where
inapplicable. File extents measure storage state at observation boundaries.
Individual sync latency and the amount written require separate instrumentation.

## JSONL and retained evidence

Output is JSON Lines, format version 1: a configuration record, two verified raw
backend sample records per pair and separate workload summaries. Raw durations
are integer nanoseconds from a monotonic clock. Summaries report min/median/max
and a ratio of reference median duration to GlifiStore median duration; a value
above one means GlifiStore was faster in that population. A zero clock interval
produces a null ratio.
No automatic success threshold or 5x claim follows from printing a ratio.

Configuration records include effective reference runtime limits, compile options,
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

The latest focused comparison measures warm BIGINT and TEXT ranges against
fresh and reused reference statements. Its separate controls measure private
append work, rollback, peak RSS and the catalog decoding phase of reopen.
[Append, range and reopen evidence](../../engineering/evidence/native-append-ranges-reopen-local-2026-12-05/README.md)

The follow-up isolates immediate rollback, repeated and unique DISTINCT
tuples, and native decoding of consolidated BIGINT columns. It records
the whole-process peaks separately from the query and codec intervals.
[INSERT, DISTINCT and consolidated decoder evidence](https://github.com/gipidevdor/GlifiStore/blob/e24157ee1dc2bc0248ad159ab8b5bab23587cb5e/engineering/evidence/native-insert-distinct-base-decode-local-2026-12-05/README.md)

The December 5 native run covered 1,000 to 100,000 rows in the stock
comparison. It included fixed-width and expanding TEXT updates, batched
updates, keyed DELETE, transactional CREATE and rollback, warm reopen,
isolated process RSS and a bounded 512-row paged control. The warm read
probe included grouping, DISTINCT, text predicates, conditional windows,
reference statement reuse and a separate automatic-participation control.
[Archived comparison](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/README.md)

The focused keyed DELETE campaign measured two native
implementations against the same reference on ordered and indirect keys.
It separated preparation, commit and WAL retirement and verified every
surviving row, including after file reopen.
[Keyed DELETE comparison](../../engineering/evidence/native-keyed-delete-local-2026-12-05/README.md)

The preceding comparison retains its historical method and Git links to its
original raw results. [Earlier matched campaign](../../engineering/evidence/native-reference-comparison-local-2026-12-02/README.md)

The historical paired control measured the block aggregate refinement on
its matched integer layout.
[Historical native comparison, December 2026](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/README.md)
[Historical native comparison](https://github.com/gipidevdor/GlifiStore/blob/0d528b2d885925858100ade993da0862a59ebf59/engineering/evidence/native-reference-current-local-2026-11-30/README.md)

The subsequent OLTP campaign rotates the preceding engine, the candidate and
the reference on the same host. It covers warm primary-key reads, ordered
windows, reopen and short SQL syntax reuse.
[Historical native OLTP results](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-oltp-reads-local-2026-12-02/README.md)
