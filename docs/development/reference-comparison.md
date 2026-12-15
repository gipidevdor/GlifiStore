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
The [scale model](../spec/models/native-reference-scale.md) defines the procedure.
Append `--paged-consolidation` to a native consolidated durable scale command
to request the opt-in fixed-width route. The record includes
`"paged_consolidation":true` for that request. The ordinary route still
handles unsupported shapes. Add `--one-worker` for a single-participant control
within that opt-in profile.

The [current native V3 comparison](../../engineering/evidence/native-v3-paged-reference-2026-12-13/README.md)
reports first and repeated reads, durability phases, file allocation and RSS
for one table through 1,000,000 rows and 30 columns. Separate controls verify
rejection of the next row in both V3 layouts, in-memory aggregates, committed
point updates and an ordered window without an index.

The [paired V3 optimization campaign](../../engineering/evidence/native-v3-paged-efficiency-2026-12-13/README.md)
measures the effect of checked ordered-window reuse, point staging, durable
aggregates and WAL transfers. It reports first reads and repeated calls
separately and retains the reference-engine control at the million-row shape.

The [paired V3 read reuse campaign](../../engineering/evidence/native-v3-paged-read-reuse-2026-12-13/README.md)
measures repeated absent TEXT keys after a verified directory traversal and
the first narrow BIGINT interval over wide delta rows. It includes a range-only
TEXT control and reports the selected historical latency criteria separately.

The [native inline TEXT campaign](../../engineering/evidence/native-v3-inline-text-2026-12-15/README.md)
measures the first absence scan and isolated 16-row intervals before and after
the allocation-free inline check. It includes a fixture with an overflow key
and records the host difference that prevented the pinned historical comparison.

The [native V3 binding reuse campaign](../../engineering/evidence/native-v3-binding-reuse-2026-12-15/README.md)
measures repeated point lookups, unfiltered counts and zero-row SELECTs. It
isolates the effect of sharing checked metadata on the same file and exact
epoch, with per-process latency and peak RSS.

The [native V3 WAL apply campaign](../../engineering/evidence/native-v3-wal-apply-2026-12-15/README.md)
measures contiguous redo transfers in staged commits and paged consolidation.
It retains durable commit, reopen and RSS observations independently.

The [historical V3 results](../../engineering/evidence/native-v3-cross-paths-local-2026-12-12/README.md)
cover one durable table of up to 1,000,000 rows and 30 columns, with and without
consolidation. Both layouts verify the derived self-join at that size.
Additional controls measure one-worker consolidation, signed-key joins and
filtered aggregate variability. The [preceding V3 campaign](../../engineering/evidence/native-v3-algorithm-review-local-2026-12-12/README.md)
measures durable single-row append to an existing ordered BIGINT table and
checks the previous snapshot and reopened result.

The [cold SQL read campaign](../../engineering/evidence/native-v3-paged-reads-local-2026-12-12/README.md)
pairs two GlifiStore revisions on the same V3 checkpoints. It separates
public open, first query and process peak RSS for demand-paged reads
and a resident ordered query.

The stock comparator uses one GlifiStore participant. The scale comparator
uses the default `max_workers = 0`, which selects a cap of one to eight
participants according to the host's hardware concurrency. The cap includes
the caller. The campaign runs one timed process at a time.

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

Use the [retention registry](../../engineering/benchmark-retention.json)
to find the accepted current campaigns and their source manifests. Earlier
comparisons remain inspectable in the
[benchmark documentation archive](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/development/reference-comparison.md).

## Protected native measurements

The [performance invariants](../spec/models/native-performance-invariants.md)
pin the accepted source, fixture digests and limits for the protected native
cases. Configure native Release builds with SQL reference comparison enabled
for both clean source checkouts. Pass those build directories and the exact
candidate revision to the qualification runner. It refreshes both builds,
links the probes afresh and writes the observations and their provenance to a
new evidence directory.

```sh
python3 engineering/qualify_native_performance.py \
  --prior-build "$PRIOR_RELEASE" --candidate-build "$CANDIDATE_RELEASE" \
  --candidate-revision "$CANDIDATE_REVISION" --output "$NEW_EVIDENCE_DIRECTORY"
```

Exit 0 records a pass for all protected measurements. Exit 1 records a
measured regression. Exit 2 reports an inconclusive run. Preserve a matching
raw trace and its provenance when accepting a candidate. The contract also
records a separate 21-pair control for the composite in-memory DELETE.
The original
[algebra campaign](../../engineering/evidence/native-execution-algebra-local-2026-12-06/README.md)
retains its own reproduction procedure.
