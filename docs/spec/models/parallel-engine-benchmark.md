# Native parallel engine benchmark model

Reviewed prior contract. The [benchmark source](../../../benchmarks/parallel_engine.cpp)
exercises the public C++23 database API under the
[macOS platform decision](../../adr/0007-macos-first-platform-boundary.md).

## State and modes

`M = (Q,D,Σ,→,Q0,Inv,Out)` uses
`Q = {arguments, prepare, warm, measure, compare, emit, complete, rejected}`
and `Q0 = {arguments}`. Data includes configuration, deterministic table rows,
at most two active in-memory databases, ordered sample pairs, and expected
results. The caller owns preparation, timing and verification. The database
owns worker lifetime and joins work before releasing borrowed call inputs.

The two workloads are `select` and `consolidate`, each with reference and
opt-in modes. Both modes set `max_workers = 4`. The SELECT comparison toggles
`enable_parallel_queries` only. The consolidation comparison toggles
`enable_catalog_wide_consolidation` only. Both modes explicitly disable
parallel count scans and range splitting to isolate these scheduling
experiments. Other engine configuration is shared by the compared runs.

## Guarded transitions

| Transition | Guard, effect and outcome |
| --- | --- |
| `arguments → prepare` | Admit one optional odd sample count in 1 through 9. Default to five. Reject malformed arguments with a diagnostic and nonzero status. |
| `prepare → warm` for SELECT | Seed one HYBRID table with 4,096 or 16,384 rows and four projected columns. Consolidate the initial rows, then append a deterministic 17-row delta. Use identical catalog contents in both databases. Setup creates no persistent files. |
| `prepare → warm` for consolidation | Seed eight HYBRID tables with one BIGINT column and 1,024 or 4,096 rows per table. Use matching database contents and fresh handles for every call. This case measures a first explicit consolidation, including any lazy pool startup. |
| `warm → measure` | Run one reference/opt-in warmup pair excluded from the sample set. SELECT retains both databases for timed pairs, allowing any workers created by warmup to remain live. Each consolidation warmup or sample opens, seeds, verifies and closes its own database. |
| `measure → compare` | Record elapsed steady-clock nanoseconds around one `Database::query` or `Database::consolidate` call. For a timed pair, alternate which mode runs first. Verification, setup, result destruction and CSV emission happen outside timing. |
| `compare → measure` | Check the successful result and verify each seeded row against the generating formula. For query cases, compare columns and row order. For consolidation, query each narrow table after the measured operation. A mismatch or API error rejects the run. |
| `compare → emit → prepare/complete` | Once both modes have completed all their samples in a workload, print one CSV row per sample. Record operation, base rows per table, delta rows per table, table count, worker budget, mode (`reference` or `opt_in`), pair iteration, position in that pair, elapsed nanoseconds and mode median. |
| Any active state `→ rejected` | Report a diagnostic and nonzero status. RAII releases the active handles. A setup, API or verification failure prevents emission of the current workload's samples. A stream failure during emission can leave a partial CSV. |

## Invariants and verification

- Timed calls use native steady time, a single caller and at most four total
  participants within each database. Reference and opt-in calls use identical
  logical work and volume. The launcher should run the benchmark after other
  verification work completes to reduce external workload effects.
- Inserts are limited to 512 rows per statement. Setup and verification are
  outside the measured call. Two in-memory handles per SELECT case or one per
  consolidation case bound active fixtures. A case has at most 32,768 seeded
  rows and 65,604 cells per database. Fixture sizes exclude result buffers and
  allocator overhead.
- Source rows use an index and deterministic fixed-width values and text.
  Verification checks values rather than only row counts or digests. The
  benchmark itself does not expose worker scheduling or counts of callbacks.
  Execution-path witnesses and serial equivalence also belong in native tests.
- A build in uninstrumented native Release mode with default platform flags
  supplies descriptive timings. Retain raw samples, median, exact target,
  compiler, SDK, operating system and hardware. A run establishes no universal
  speedup, default threshold or cross-platform equivalence.

`prepare` constructs the seeded databases and `run_pairs` admits only verified
samples to the sequence. `measure_select` and `measure_consolidation` stop the
clock before checking the result. The mode flags affect only the measured
operator's admission. Query preparation can start the existing consolidation
executor in both modes. The SELECT samples therefore use warmed handles, while
each consolidation measurement includes first-call setup inside `consolidate`.

## Run the benchmark

```sh
cmake --preset release -DGLIFISTORE_BENCHMARKS=ON
cmake --build --preset release --target glifistore_parallel_benchmark
build/glifistore_parallel_benchmark > parallel-engine.csv
```

Pass `1` for a one-pair smoke run. The default produces five pairs for each of
four workloads. Nonzero exit status rejects a run. Positional `2` checks
argument rejection before work begins.
