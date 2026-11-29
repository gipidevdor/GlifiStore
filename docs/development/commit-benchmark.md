# Bounded commit-cost experiment

This opt-in C++23 experiment measures the complete-payload API, including the
current incremental v2 page persistence. Historical v1 results used whole-payload
WAL/main writes. It is not a reference engine comparison or a performance
acceptance gate. It changes no `.gsdb` bytes, persistence ordering, isolation or
durability flags. Native synchronization is exercised; physical power-loss
durability remains unqualified.

Record container version and the selected sync primitive with every run. Current
macOS uses `F_FULLFSYNC`; earlier `fsync` timings are not a durability-matched
baseline. A successful fixed-size update may have zero file growth while still
writing roots, WAL and dirty pages. The separate
[v2 write-budget witnesses](../spec/models/incremental-page-wal-verification.md)
count logical VFS write requests, not physical device traffic. Encoding, comparison
and complete payload CRC remain linear CPU work.

## Operational contract specified before implementation

`M=(Q,D,Sigma,->,Q0,Inv,Out)` uses
`Q={arguments,own_scratch,setup,measure,verify,emit,cleanup,done,failed}` and
`Q0={arguments}`. `D` includes an exclusively created scratch directory, workload,
owned database/file handles, sample records and file-size observations. Modes are
`{snapshot_commit,transaction_commit,database_execute}`. Checked failures return
`Result<T>`; process main reports a diagnostic/nonzero status. Exceptional standard
allocation or stream failures are contained at the process boundary where possible.

| Transition | Guard, effect and outcome |
| --- | --- |
| arguments -> own_scratch | Admit odd iteration counts 1..9 and maximum data size 0..4 MiB. Parent directory is explicit or the user's cache directory. |
| own_scratch -> setup | Atomically create a new uniquely named owned child directory. An existing child is never adopted or deleted. |
| setup -> measure | Create one fresh persistent database per mode/size; generate and commit its initial data outside timing. SQL setup uses one parameterized 128-row INSERT rather than repeated growing commits. Raw mode also seeds a full snapshot before timing replacements. |
| measure -> verify | Record every successful API duration and main-file growth; file-size observations are outside timing. Any API failure ends the campaign instead of reporting a successful sample. |
| verify -> emit | Reopen after the measured work and check final generation/payload or logical row/tick result. Emit raw samples plus minimum/median/maximum; no statistical confidence claim. |
| emit -> cleanup -> setup/done | Close handles and remove only the owned case's database/WAL, then eventually the owned directory. Cleanup failure is reported; destructors retain a best-effort fallback. |
| any active state -> failed | Report the error, close owned handles and attempt owned scratch cleanup. An indeterminate commit is not retried as if it rolled back. |

**BENCH-1:** no timed sample includes setup, explicit verification, CSV output or
filesystem-size probes. Normal API internal work and its synchronization remain
inside that API's duration.
**BENCH-2:** each sample changes only one row's fixed-width `tick` value in SQL
modes. The encoded catalog size stays constant across those samples; the database
still serializes its full catalog. Raw mode commits a known byte payload.
**BENCH-3:** at most one case's `.gsdb`/WAL pair remains between cases. With the
4 MiB data cap and at most nine iterations, scratch remains below 128 MiB for this
specific format/workload; this is not a general database space guarantee.
**BENCH-4:** file growth is not total write traffic: it excludes overwritten
superblocks and WAL writes/truncation. A zero resident WAL after commit does not
mean zero WAL traffic. The benchmark does not infer device-written bytes.

## What the three paths measure

- `snapshot_commit`: `SnapshotFile::commit` for a raw owning byte payload. This
  includes the current snapshot copy, CRC, WAL and checkpoint publication work.
  The initial same-sized snapshot was committed outside timing, so measured calls
  replace an existing payload rather than measuring database creation.
- `transaction_commit`: stage one UPDATE before timing, then time only
  `Transaction::commit`. This includes commit serialization and persistence, while
  excluding the earlier statement's candidate copy and validation encoding.
- `database_execute`: time `Database::execute` for the same UPDATE, including
  transaction creation, parsing/binding, candidate copying, statement validation,
  encoding and commit. Differences between paths are descriptive observations,
  not an additive decomposition of every internal cost.

The default requested sizes are 0, 64 KiB, 256 KiB, 1 MiB and 4 MiB, with three
measured iterations per mode/size. SQL requested size denotes total text bytes,
not exact payload size. Actual serialized payload size is measured separately via
the snapshot reader outside timing. Even the zero-text SQL case has schema and
128 records, so it is not equivalent to an empty raw payload.

## Build and run

The parent CMake project exposes opt-in `GLIFISTORE_BENCHMARKS` and target
`glifistore_commit_benchmark`. Use a separate campaign in the shared build tree:

```sh
cmake --preset release -DGLIFISTORE_BENCHMARKS=ON
cmake --build --preset release --target glifistore_commit_benchmark
build/glifistore_commit_benchmark --directory "$HOME/Library/Caches/glifistore-benchmarks" > commit-cost.csv
```

Use `--max-bytes 65536 --iterations 1` for a bounded smoke experiment or
`--self-test` for argument/statistic checks without creating databases. The
program prints CSV on stdout and diagnostics on stderr; it creates no output CSV
unless the caller redirects stdout. `--directory` selects a parent, not a database
path. Existing files in that parent are preserved.

Record the exact source revision/working-tree hashes, compiler, build type,
instrumentation, OS/SDK, device/filesystem, available space, workload options and
raw samples. Use an optimized uninstrumented build for performance observations.
OS caches, sync behavior, background workload and hardware affect timings. Small
sample counts justify descriptive minimum/median/maximum only; no p95, confidence
interval, steady-state throughput or guaranteed speedup is reported.

Inspect how both latency and file growth change with actual catalog bytes. This
experiment can motivate a later delta/WAL/checkpoint ADR; it does not by itself
select its page format, recovery protocol or crossover threshold.

The [native campaign of 2026-11-29](../../engineering/evidence/snapshot-fault-local-2026-11-29/README.md)
retains the first bounded observations, raw samples, source hashes and limits.
