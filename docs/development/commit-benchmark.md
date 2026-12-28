# Native V3 commit cost

This experiment measures V3 publication through the public SQL writer.
Both routes use a private file database and the same native sync protocol.
One measures an explicit transaction's commit. The other includes the implicit
transaction and statement in `Database::execute`. Each timed success is
checked against the expected durable value after reopen.

## Run

```sh
cmake --preset release -DGLIFISTORE_BENCHMARKS=ON
cmake --build --preset release --target glifistore_commit_benchmark
build/glifistore_commit_benchmark --iterations 5 --max-bytes 1048576
```

## Attribute physical work to an explicit commit

For a local comparison select one `--checkpoint-study` policy per invocation.
Choose `synchronous`, `automatic`, `retained`, `deferred`, `each`, `four` or `eight`. This implies explicit
commit metrics. Start each private series at a settled boundary and stage
identical point edits. Disable automatic small deferral in the synchronous
control. Retained redo and broad deferred checkpoint use explicit owner
options. Automatic keeps ordinary dispatch. The last three policies request
conditional retirement at one, four or eight records. Rotate the first case across invocations and preserve the
original result and reopen checks.

Time the explicit commit and each post-acknowledgement maintenance call
separately. Charge a final unconditional settlement to the last row in
every series. Aggregate the two clocks once each, including skipped
checks. The sum excludes statement staging, receipt checks, fixture work
and reopen. Record retirement and owner-local queue observations only in
this extended output. The log may already have retired inside publication.
Compare actual protocols and barriers before interpreting a timing change.
This local profile has no retained qualification claim.

## Physical commit attribution

```sh
build/glifistore_commit_benchmark --iterations 3 --max-bytes 65536 --commit-metrics
```

This opt-in run uses the explicit transaction route. Its clock includes
delivery of the calling transaction's own receipt. Each CSV row reports
the acknowledged generation, selected transport, exclusion and retirement
reasons, retained prefix on entry, write bytes, calls and synchronization
costs for each file, reader gate wait and publication time.
WAL residency is the length after acknowledgement. Transfer bytes count
successful writes even when a later truncation leaves that length zero.
For example, split samples by protocol before comparing synchronization
counts. See the [admission and receipt checks](../spec/models/commit-benchmark.md).

## Scope

The optional directory names a parent for private scratch. Iteration counts
are odd and within the tool's admitted range. The maximum requested payload
is 4 MiB. The experiment selects sizes from zero through that maximum, and
includes the exact supplied endpoint. Fixture creation and initial population
occur outside the timing boundary.

The CSV includes mode, requested data bytes, initial main extent, per-iteration
latency, summary statistics, main growth and resident WAL bytes. Main growth
includes copy-on-write pages. It measures the physical output of the
tested V3 publication path. The file-level cost does not establish a
query-latency, peak-memory or physical power-loss qualification result.

The superseded snapshot experiment and its command are retained in
[the prior source revision](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/development/commit-benchmark.md).
