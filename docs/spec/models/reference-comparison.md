# Component model: bounded independent comparison

- Requirements: GFS-REFERENCE-BENCH-001 and the target-only GFS-REFERENCE-001.
- Authority: [Capacity and performance targets](../capacity-performance-targets.md),
  [ADR 0010](../../adr/0010-capacity-performance-target.md),
  [C++23 policy](../../development/cpp23-policy.md).
- Status: **[P] prior implementation contract**. This model must be reviewed before
  benchmark code is introduced. A later passing campaign supplies only its stated
  implementation correspondence and explored bounds, not universal speedup.

## States, modes and ownership

Instantiate `M=(Q,D,Sigma,->,Q0,Inv,Out)` under the
[modelling contract](../operational-model-v1.md).

`Q={arguments,own_scratch,setup,insert,aggregate,verify,close,emit,cleanup,done,failed}`;
`Q0={arguments}`. `D` owns admitted arguments, the deterministic input generator,
backend handles, statements, transaction state, raw timing records and expected
results. File mode additionally owns one exclusively created child directory and
only the files created beneath it. A parent directory is borrowed, never adopted
or recursively removed. Reference statements borrow their still-live database.

Orthogonal modes are backend `{glifistore,reference}`, storage `{memory,file}` and
sample order `{glifistore_first,reference_first}`. Arguments fix storage mode for the
whole process. Every sample starts fresh databases and alternates backend order.
All benchmark operations run on the caller thread; GlifiStore selects one worker
and disables optional query/consolidation parallelism. There are no concurrent
benchmark clients and no background workload under the program's ownership.

The optional reference library is linked only into this benchmark. It does not
become a database runtime dependency or a persistence backend for GlifiStore.

## Admission and workload

CLI: `--rows N --samples N --mode memory|file --directory PATH`. Rows are admitted
in `1..100000`, default `1000`; samples are odd `1..9`, default `3`; mode defaults
to memory. File mode requires an explicit parent directory. Invalid, repeated,
unknown or overflowing arguments fail before creating databases. A self-test may
exercise argument/statistic logic without producing performance observations.

Each backend uses two `BIGINT NOT NULL` columns, `id` and `value`, with no index or
primary key. IDs are `1..N`; values are `id % 997 - 498`. An independent integer
oracle checks count `N`, ID sum `N*(N+1)/2` and value sum
`r*(r+1)/2 - 498*r`, where `r=N%997`; every complete 997-value cycle sums to zero.
Checked arithmetic must admit these expressions at the largest input. A fresh schema is
created outside timing. Both backends insert in batches of at most 128 rows with
the same positional-parameter SQL. They parse/prepare each batch anew and bind
the same typed integers; no backend receives prepared-statement reuse that the
other backend lacks. Input SQL and typed batches are generated once outside both
timers and borrowed equally by the backend runs. One explicit transaction contains
every insertion. This measures submission/execution of already generated input,
not end-to-end application data generation.

Workloads are measured separately:

- `bulk_insert`: begin the transaction, execute all batches, then complete the
  specified commit/retirement operation. Normal backend SQL parsing/preparation,
  parameter binding, execution and finalization belong inside this interval.
  In file mode, the reference engine explicitly completes a `TRUNCATE` WAL
  checkpoint after COMMIT inside the same interval; GlifiStore's normal commit already checkpoints and
  retires its WAL. Initial schema checkpoint is outside the interval.
- `aggregate`: execute `COUNT(*)`, `SUM(value)` and `SUM(id)` over all inserted
  rows and materialize their single result row. Result validation is outside the
  interval. Do not infer point-lookup, index, join or concurrent-writer performance.

Memory and file records are distinct populations. File mode requests reference WAL mode
with `synchronous=FULL`, `fullfsync=ON` and `checkpoint_fullfsync=ON`, and reads back
the effective settings. No `OFF` or `NORMAL` synchronization result can be used as
a matching durable comparison. GlifiStore uses its normal platform synchronization
and commit protocol without a benchmark-specific durability shortcut. Publication,
checkpoint and WAL retirement costs must be named explicitly for both backends;
equal setting names do not prove equal physical durability. Reopen verification
and filesystem-size inspection remain outside measured intervals.

## Guarded transitions

| From | Event / guard | Action and observable effect | Outcome / successor |
| --- | --- | --- | --- |
| arguments | Complete arguments satisfy all bounds | Fix immutable options; compute expected results | `ok` -> own_scratch in file mode, otherwise setup |
| arguments | Invalid or overflowing input | Emit diagnostic; create no database or directory | checked error -> failed |
| own_scratch | Exclusive child creation succeeds | Own the new directory; preserve all pre-existing paths | `ok` -> setup |
| setup | Fresh backend opens and schema/settings succeed | Record effective configuration outside timing | `ok` -> insert |
| insert | Begin succeeds; every batch succeeds | Commit one complete deterministic dataset; retain elapsed time only after success | `ok` -> aggregate |
| aggregate | Query succeeds | Own one complete result and elapsed time | `ok` -> verify |
| verify | Types, count and both sums equal independent expectations | Mark this backend/sample valid; in file mode verify persisted values after closing/reopening | `ok` -> close |
| close | All statements/transactions can be released | Close handles before deleting their files | `ok` -> next backend/setup, or emit after both validate |
| emit | Both backend records for the sample are verified | Emit raw records and a descriptive ratio; emit min/median/max only for complete populations | `ok` -> cleanup/next sample |
| cleanup | Only exclusively owned paths are selected | Remove generated databases, WAL/sidecars and child directory | `ok` -> done; cleanup error -> failed |
| any active state | API, verification, allocation or I/O failure | Emit diagnostic/nonzero status; suppress a success ratio for the failed pair; close then attempt owned cleanup | error -> failed |

A failed or indeterminate commit is never automatically retried. C++ RAII owns
native reference handles and statements, transaction rollback and scratch lifetime.
Explicit cleanup reports failure; a destructor can provide only a best-effort
fallback. Tool-level exceptional failures are contained at the process boundary.

## Invariants and refinement obligations

| ID | Predicate at observation boundary | Implementation obligation |
| --- | --- | --- |
| SQLCMP-1 | Inputs, transaction scope and expected SQL values are equal | Same typed data generator, batch SQL and cardinality; exact integer oracle independent of either engine |
| SQLCMP-2 | A reported successful sample has a successful commit and exact checked result | Check every API return and result type; reject mismatches and incomplete samples |
| SQLCMP-3 | Setup, diagnostics, explicit correctness checks and cleanup are not timed | Use a monotonic clock around the specified normal API interval only |
| SQLCMP-4 | No existing user file is overwritten or deleted | Exclusive child ownership; close handles before removing only owned paths |
| SQLCMP-5 | Ratios have declared direction and population | Report `reference_duration / glifistore_duration`; keep operation, storage, dataset and configuration fixed |
| SQLCMP-6 | Configuration and result are reproducible inputs, timing is an observation | Record the reference engine runtime version/source ID, compile options, effective limits and PRAGMAs, GlifiStore configuration, row/sample counts and raw durations |
| SQLCMP-7 | A result does not silently weaken persistence | Report native sync selection and effective reference settings; file observations do not assert physical-durability equivalence |

The output identifies its format version and emits machine-readable sample and
configuration records. Parent evidence must identify the exact source revision,
compiler/standard library, optimization/sanitizer flags, OS/SDK, CPU, filesystem,
storage device where known, command line and any competing workload. Missing
environment facts remain explicitly unknown; the executable must not invent them.

The model does not add a global memory budget. Same-process peak RSS is a
high-water mark affected by earlier backends and cannot be attributed as one
backend's peak. A later memory comparison requires isolated processes and separate
execution/retention phases; it is not derived from these latency samples.

## Progress, bounds and verification

There are at most nine pairs of fresh databases, 100000 rows per backend and
ceil(rows/128) insert batches. One backend's handles and owned files must be closed
and cleaned before unbounded accumulation of later samples. Allocator capacity,
OS scheduling, device response time and total process RSS are not bounded by the
row/sample cap. No fairness, real-time or deadline guarantee follows.

Implementation verification must include argument boundaries and malformed input,
normal memory execution, small file execution, exact aggregate output, backend
failure handling, existing-parent sentinel preservation and cleanup. Retain raw
samples and configuration for an optimized uninstrumented comparison; use separate
instrumented runs for correctness. Instrumented or nonoptimized results must be
marked ineligible for performance claims. A few samples support descriptive medians only,
without a confidence interval, p95 or steady-state throughput claim.

The initial two-workload harness is a baseline instrument. It does not discharge
the capacity targets, full SQL feature parity, all isolation/failure cases,
5x speedup or durability qualification. Expand workloads and verification through
reviewed models before making those claims.

## Point UPDATE workload [P]

`--workload point-update` selects a separate sample population. Omission keeps
the original workload and output. Storage and backend order remain orthogonal.
The point fixture uses `id INTEGER PRIMARY KEY NOT NULL` and
`value BIGINT NOT NULL`, the existing bounded row count and integer generator,
and one committed seed. The same parameters identify key `1` and assign
`-496` to its value, whose seed is `-497`. This keeps the value fixed-width in
GlifiStore and within the same reference integer storage class and byte width.
Setup, including complete retirement of the seed WAL on either backend, is
outside timing. The reference engine retains the same checked WAL and synchronization settings.

| From | Guard, action and observation | Outcome / successor |
| --- | --- | --- |
| setup | Fresh seed fully committed and checkpointed when applicable | `ok` -> prepare_update |
| prepare_update | Begin a transaction and execute the same bound UPDATE. Record API time and require one affected row | `ok` -> commit_update |
| commit_update | Commit through the native API. Record elapsed time and inspect file-mode WAL size outside timing with the handle live | `ok` -> checkpoint_update for the reference file, otherwise verify |
| checkpoint_update | Run a checked reference `TRUNCATE` checkpoint and record elapsed time separately | `ok` -> verify |
| verify | Check every integer key and value against the generator with the one expected replacement. For file mode close and reopen before checking | `ok` -> close; any mismatch -> failed |

The point update is the sole measured mutation, one per fresh sample per backend.
The GlifiStore commit interval includes checkpoint and WAL retirement. The reference engine's
file commit interval excludes its separate checkpoint. Per-backend commit
medians and a comparison of commit plus retirement identify these boundaries
explicitly. The reference checkpoint interval is absent for memory and for
GlifiStore. WAL size is file extent, with no implication about bytes written,
number of sync requests or duration of individual sync operations. Same-process
RSS remains unattributed. Verification and deletion of files reuse the existing
ownership and failure rules. Bounds stay fixed by the current schema and row cap.

Verify default output compatibility, rejection of unknown or repeated workload
options, point UPDATE and full value agreement in memory and after file reopen,
the separate file-mode checkpoint observation, and cleanup of only owned paths.

### Page-size and sync controls

The page-size control sets the reference page size on a new file before
enabling WAL or installing the schema. Admit 4,096 or 16,384 bytes and verify
the selected size, effective cache budget and existing synchronization settings.
Use the same stock fixture, key, API boundaries and result oracle for each
setting. Timed setup excludes page-size configuration. Record the commit and
checkpoint intervals separately, and compare the two settings in serial
paired blocks.

A separate native diagnostic uses a committed stock-like primary-key fixture.
During the successful GlifiStore commit, observe each full-sync request and its
result by descriptor role. Check the mutation and recovery result after the
observed interval. The probe records synchronization counts and their ordering
without using instrumented intervals as latency evidence.

## Variable-width point UPDATE control

Use the same file lifecycle and timing boundaries as the fixed-width control.
Admit a fresh keyed table with at most 100,000 rows and one short TEXT value
per row. Seed and retire the seed WAL outside timing. Replace the first key's
value with one longer bound string, then record prepare, commit, and reference
checkpoint intervals separately. Verify all IDs and both value classes after
reopen. An incomplete update or different value set invalidates the pair.

The longer value exercises the ordinary extent-changing catalog path on the
engine. Neither engine's fixture approaches its admitted catalog byte limit.
Fixture setup and verification visit all rows, with one measured mutation.
Storage is O(rows) in the fixture and the scratch owner removes its files after
both handles close. The intervals include the native persistence policies
defined above. They carry no per-sync or device durability claim.

## Warm reads and prepared statement control

These are separate local comparison populations. The ordinary harness and its
arguments remain the stock comparison. A supplementary read probe admits
1,000, 50,000 or 100,000 rows in memory and 1,000 or 100,000 rows on file.
It reuses the
stock non-null BIGINT data generator and creates a keyed table with the
stock integer primary key and an unindexed table. An isolated comparison
sample owns both tables for one backend. File samples use the stock
configuration checks, one retired seed commit per table, and verified
owned scratch cleanup.

| State and guard | Transition and outcome |
| --- | --- |
| `Seeded` | Admit a point hit, point miss, ordered 16-row key range, unindexed filtered count, or unindexed ordered top 16. Each fixture supplies fixed typed parameters, expected column labels and an independent integer row oracle. |
| `Warmed` | Run and verify at least one result per case before measurement. Open handles and seed values remain live. Timed reads use the same logical predicate, ordering and window. Each backend uses its documented pagination spelling. |
| `Measuring` | Time bounded repetitions of bind, execute and owning result construction. The ordinary mode also includes parsing/preparation per call. The reference reuse mode prepares once outside the interval and checks reset after each materialized result. Start and stop the timer before checking each result. |
| `Verifying` | Check exact labels, integer values and row order or absence for each result. Reject an incomplete case. Alternate backend process order over accepted pairs and keep storage, shape and preparation modes identifiable. |
| `Closing` | Finalize prepared statements and close handles before deleting only owned files. Report the scan participant setting separately from the serial population. |

Point requests vary the requested integer keys. The fixture derives each
expected value from its key, computes the ordered key range directly, and
computes the unindexed count and top rows once from the seed formula.
Memory and already-open file reads are distinct from the warm reopen
probe. Automatic scan participation is a separate GlifiStore control
over the same in-memory 100,000-row inputs. No concurrency workload,
cache-cold result or asynchronous write timing follows from these reads.

A separate prepared INSERT control uses the stock memory schema, batch
generator, 1,000 and 100,000 rows and one explicit all-or-nothing transaction.
In reuse mode, prepare one statement for each distinct batch shape during
the timed transaction. Bind every parameter slot, execute and check the
affected rows, then reset before the next batch. Finalize both statement
owners before commit. Both the ordinary and reuse populations
verify exact aggregate results after commit. Compare the ordinary stock
transaction and the reuse control as separate API scenarios with equal
data rather than combining their times.

## Character predicates and row-layout counts

The in-memory control admits 1 or 32,768 rows of four fixed row types in an
unindexed table. It checks case-sensitive ASCII matching and Unicode scalar
width before admitting the nine workload cases. One participant executes
each case using a fixed bound value. One mode prepares the reference
statement on each call. The other prepares and binds once, then resets and
executes the statement on each call. Count any automatic repreparations
separately. Each timed result must match the independent scalar oracle
before the sample is published. Fresh processes and balanced invocation
order isolate each backend's elapsed intervals and whole-process RSS.

The computed cardinality after LIKE uses an expression to exercise the
ordinary result path. The direct counts cover all matching rows, a non-null
BIGINT column and an empty result from a text predicate. Retain the computed
count as a generic comparator. This row-layout population is separate from
the typed BIGINT filtered count in the warm read probe.

The supplementary probes and their exact-output checks are locally
exercised on the declared host and input sizes.
[Earlier native comparison](../../../engineering/evidence/native-reference-comparison-local-2026-12-02/README.md)
[Historical native comparison, December 2026](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/README.md)

## Extended relational, persistence and resource observations

The December 5 campaign adds bounded relational and mutation cases to the
existing matched populations. Each file sample owns a fresh database and
verifies its settings. Each warm query uses a verified seed and an open handle.
Only identical logical outcomes admit a pair. Keep statement preparation modes,
participant counts, row layout, and memory or file mode separate in summaries.

| State and guard | Transition and outcome |
| --- | --- |
| `Seeded`, shared relational semantics | Admit typed integer, shared TEXT and NULL cases for grouped aggregates, `HAVING`, `DISTINCT`, `CASE`, `IN`, character predicates and ordered projection. Build an independent oracle from the seed. Compare labels, NULLs, values and row order when specified. |
| `Warmed`, validated read shape | Measure evaluation and owning result construction with the declared parameter and statement lifecycle. Validate every timed result outside its timed interval. Query plans, when collected, are untimed observations. |
| `Seeded`, bounded keyed mutation | Execute a point deletion, one replacement or a small batch under an explicit transaction. Verify affected-row counts and the complete final row set. File runs verify the result again after reopen. |
| `Empty`, schema and rollback control | Time transactional `CREATE TABLE` through WAL retirement. Verify the empty relation, seed it, then measure a keyed `DELETE`, `UPDATE` and `INSERT` before a separate rollback interval. Verify every seed row after rollback and after reopening a file. Deleting before inserting respects the row cap across intermediates. |
| `Committed`, file sample | Keep preparation, native COMMIT and optional explicit checkpoint in separate fields. Derive time through WAL retirement from durations of the same sample. |
| `Closed`, warm reopen control | Open the committed file and execute the first exact keyed read. Retain the two intervals and their within-sample sum. The OS page cache is warm. |
| `Isolated`, resource observation | Launch one backend in a fresh process. Record its peak RSS across fixture creation, execution and verification. File sizes are observed after close. |

Rows stay within the 100,000 per-table and one-million-cell catalog bounds.
Matched tests use bounded deterministic fixtures. Reference prepared reuse and
automatic GlifiStore participation are separately reported controls. Timed
processes run serially. Unsupported or differently typed SQL stays in the
native correctness suites. The populations establish local medians and ranges
under the measured cache, API and synchronization settings.
[Archived native comparison evidence](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/README.md)
