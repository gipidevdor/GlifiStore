# Warm SQL reads

The probe uses a dense primary-key table and a separate unindexed table with
matching integer values. It executes point hits and misses, 16-row key-ordered
windows, filtered counts, and unindexed top-16 queries. Each timed operation
produces owned rows and column labels. Independent oracles check value, type,
order, cardinality and labels after the timer. The paired runner also compares
exact result digests across engines and reference statement modes.

The sizes are 1,000, 50,000 and 100,000 rows per table in memory and 1,000 and
100,000 rows on file. The matched populations use one GlifiStore participant
and zero auxiliary reference workers. A separate optional 100,000-row in-memory
control measures GlifiStore with the default bounded worker configuration.

Each reference query either prepares and finalizes on every call or reuses one
prepared statement per workload, rebinding and resetting for each query.
GlifiStore uses its public query API and its ordinary syntax-cache behavior.
Fixture creation, checkpointing the seed transactions, and query warmup are
outside the timer. File mode times warm reads over a live seeded handle, after
configured durability and seed WAL retirement. The reference file mode requests
and checks WAL, synchronous FULL, fullfsync and checkpoint_fullfsync. Neither
engine runs a write inside the timed interval.

Each backend process runs the same deterministic parameter sequence. Point
workloads use 2,048 queries each, the ordered window uses 256, the count uses 32,
and the unindexed top-16 uses 16. The runner alternates process order and the
reference's two statement modes. Reported latencies are per-query means within
one process sample, summarized by the median across process pairs.

## Reproduction

Enable the optional comparison in a native Release build with the compile
command export enabled. From the repository root, set `BUILD` to the build
directory, `EVIDENCE` to this directory and `WORK` to a private scratch directory.
Use empty data and result directories. Commands assume Python 3 and the reference
development package selected in the native comparison configuration.

```sh
python3 engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py \
  "$BUILD" "$EVIDENCE/warm-reads.cpp" "$WORK/warm-reads"
mkdir -p "$WORK/data" "$WORK/results"
python3 "$EVIDENCE/run.py" "$WORK/warm-reads" "$WORK/data" "$WORK/results" --pairs 9 --auto
```
