# SQL latency and resident memory benchmark

Prior contract for the native measurement campaign under
[ADR 0007](../../adr/0007-macos-first-platform-boundary.md). The probe exercises
the private portable SELECT entry point used after SQL parsing and a public
in-memory UPDATE. It compares two native build artifacts on one machine.

## State, modes and bounds

`M = (Q,D,Σ,→,Q0,Inv,Out)` has `Q = {Arguments, Fixture, Prepared, Running,
Verified, Reported, Failed}` and `Q0 = {Arguments}`. Data includes the chosen
workload, owning catalog fixture, parsed AST and borrowed parameters, two
steady-clock timestamps, checked outputs and one CSV record. The process owns
the fixture. A SELECT borrows its immutable source for the duration of the call
and returns owning result values.

The `count`, `aggregate` and `page` modes each use one HYBRID table with eight columns,
32,768 consolidated rows and a 17-row delta. These are 262,280 logical cells.
The fixture constructs its column segment directly in its final layout and
allocates no auxiliary full row representation for the base. It contains a
256-byte TEXT column and nullable numeric and text values. Values are
deterministic functions of the row identifier. The optional `fixture` control
constructs the same data and measures the process high-water mark without a
query. The `memory_update` mode seeds an independent 16-row ROW table using a
public in-memory database with one worker, unique BIGINT keys and 256 KiB of
TEXT per row. The seed transaction commits before the timer starts. All modes
use no persistent files.

| Transition and guard | Effect and outcome |
| --- | --- |
| `Arguments → Fixture` | Accept exactly one known workload name. Invalid arguments exit with status 2. |
| `Fixture → Prepared` | Build the stable synthetic catalog or seed the in-memory database. In query modes, parse one fixed SQL statement and prepare its BIGINT parameter. No timed work has begun. |
| `Prepared → Running` | Timestamp the start and finish of `run_select` in a query mode, or `Database::execute` for `UPDATE items SET version = version + 1 WHERE id = 0`. Each fresh process contributes one sample with no query warmup. |
| `Running → Verified` | Require successful execution and exact expected shape and typed result values. The aggregate checks its output against an independent bounded input-shape oracle. The page checks every returned identifier and text value, including NULL placement. The UPDATE checks one affected row and verifies every stored identifier, TEXT byte, and resulting version by querying the rows individually. |
| `Prepared → Verified` | In the fixture control, confirm the column geometry and delta row count. Report zero elapsed time and no output rows. |
| `Verified → Reported` | Flush one CSV record with workload, base and delta rows, columns, returned or affected row count and elapsed nanoseconds. A successful process exits 0. |
| Any active state `→ Failed` | Emit a diagnostic and exit 1 on an engine, value, resource, or output failure. Count only successful verified process samples. An output device failure can leave a partial line. |

The `count` workload binds no parameters and verifies that a plain COUNT(*)
returns the combined base and delta row count as one exact BIGINT. This bounds
result ownership to one cell and exercises the logical-row-range aggregate.
The filtered aggregate selects by identifier and Boolean value, and checks COUNT and
exact BIGINT SUM with nullable amounts. The small page filters by identifier,
then applies OFFSET and FETCH. The page check compares against the prototype's
base-then-delta traversal for this fixture. Deterministic physical input order
here supplies no SQL ordering guarantee for queries without ORDER BY.

## Measurement and refinement

`run_select` includes binding, predicate evaluation, aggregation or projection,
and owned result production. Fixture creation, parsing, result checking and
printing are outside measured SELECT latency. This isolates direct execution
from file loading, storage synchronization, database handle construction and
public SQL parsing. The measured UPDATE includes public parsing, statement
execution, statement validation and in-memory commit. Seeding, post-update
verification and printing lie outside UPDATE latency. The UPDATE mode measures
the process peak across both seeding and updating. Verifying one row at a time
bounds result ownership to one stored TEXT value.

Run the same probe and fixture implementation against pre-change and candidate
engines with matching native Release flags and one fresh child per sample. On
macOS, the launcher wraps the child in `/usr/bin/time -l` and records maximum
resident set size in bytes. This process peak includes runtime startup, fixture
creation, measured execution and result verification. The fixture control gives
the high-water mark for fixture creation in a separate child. These process
peaks are not allocation counts or isolated heap occupancy of the query.

Alternate reference and candidate execution order for each workload pair.
Retain raw samples, medians, toolchain and target identity, compile flags, and
pre-change/candidate source identity. Each build must produce the exact typed
query and update outcomes checked by the probe. The native campaign describes
these bounded workloads on one machine. Timing, RSS and SQL behavior on other
inputs and platforms remain separate work.

```sh
cmake --preset release -DGLIFISTORE_BENCHMARKS=ON
cmake --build --preset release --target glifistore_select_rss_benchmark
/usr/bin/time -l build/glifistore_select_rss_benchmark aggregate
```

The result line contains `workload,base_rows,delta_rows,columns,result_count,elapsed_ns`
with no header. The launcher collects maximum RSS from standard error. Use the
same probe and native build flags for both builds when forming paired samples.

## Pages with irregular BIGINT and NULL predicates

The `page_bigint_mixed` and `page_bigint_null` modes use the existing SELECT
fixture with the deterministic irregular BIGINT amount and validity pattern.
Both project `id` and `label` and return up to 64 rows. The former visits the
nonnegative amounts and skips the first 7,000 matches. The latter visits NULL
amounts and skips the first 2,000 matches. Both require a full page from the
bounded fixture.

The existing states, timing boundaries and failure outcomes apply. After
timing, enumerate the same logical row ordinals in fixture order, using the
generator's unsigned bits and validity rule to determine eligible ordinals
independently of SQL evaluation. Discard exactly the declared number of
eligible ordinals and check each emitted BIGINT and its complete TEXT or NULL
projection. Compare the same probe on reference and candidate native builds,
with alternating order and one sample per process. The existing monotone
`page` workload and aggregate modes supply comparison controls.

## Additional borrowed-text and catalog workloads

This amendment defines the additional measurement paths before implementation.
The existing `fixture`, `count`, `aggregate`, `page`, and `memory_update`
inputs and timing boundaries stay in effect. The new modes enter through the
same argument and process boundary, with the original table bounds and the same
single CSV record.

| Mode | Prepared input | Timed operation | Post-timer oracle and outcome |
| --- | --- | --- | --- |
| `text_filter` | Use the SELECT shape above. In this mode and `count_text` only, `body` is nullable and every eleventh body cell, including row zero, is NULL. Other body cells contain 256 copies of their row's letter. Prepare one owning TEXT parameter containing 256 `m` bytes. | Run `SELECT COUNT(*) AS n FROM samples WHERE body = ?` through `run_select`. | Verify one BIGINT result. The expected count is the number of represented ordinals whose letter is `m` and whose body is present. |
| `count_text` | Use the same nullable body fixture without parameters. | Run `SELECT COUNT(body) AS n FROM samples` through `run_select`. | Verify one BIGINT result equal to the number of represented ordinals whose body is present. |
| `encode` | Use the original SELECT fixture, including its non-nullable body cells. Derive its exact canonical byte extent analytically from the published catalog field widths, its known schemas and nullable-cell counts. Setup neither serializes nor allocates an auxiliary payload. | Call `encode_catalog` once. Both source builds compile the same probe, selecting the size-hint overload when it is available. The baseline invokes the one-argument form. | Require the analytical extent and compare each emitted byte against a streaming fixture oracle. The oracle borrows the actual payload and source cells and allocates no second payload. Print the emitted byte count in the existing `result_count` field for this mode. |

Nullable TEXT cells and the bound equality value exercise both value comparison
and NULL filtering without copying body bytes into reported results. The text
mode oracles depend only on row ordinals. The encode oracle reads the canonical
header, schema, base columns and delta values in wire order, and rejects field
mismatches, truncation and trailing bytes. Its verification observes the same
owning payload measured by the caller. It never decodes a second owning catalog.
The reserve-hint preparation occurs before timing for both binaries. Neither
oracle adds production capabilities or changes the original result, catalog or
encoding contracts.
