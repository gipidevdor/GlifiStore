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
