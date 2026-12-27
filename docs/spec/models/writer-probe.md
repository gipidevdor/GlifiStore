# Single writer durable publication probe [I]

One private native file, one SQL owner and one writer use the ordinary
automatic publication policy with commit accounting enabled. Accept an
existing parent directory, exactly 100,000 or 1,000,000 rows, one of
`bigint` and `text`, and 1 through 63 iterations per phase. Reject other
arguments before touching storage. Reserve one unique child and clean up
only that child on success or unwind. Use the existing native benchmark
failure boundary. A failed operation invalidates the run.

Seed `edits (id BIGINT PRIMARY KEY, v BIGINT NOT NULL)` or its TEXT payload
variant with row storage and ascending keys 1..N. Insert at most 1,024 rows
per bound statement in one transaction. Initial values are zero or sixteen
lowercase a bytes. Commit, checkpoint and reopen before warming key one
and checkpointing once. Setup and this first mutation are untimed. Exclude
all fixture, validation, output and cleanup work from measured intervals.
Reopening exercises the normal file path without promising cold device caches.

For global zero-based ordinal i choose 1 + ((i + 1) × 7919) mod N. Both row
counts are coprime to this stride. Each target differs from the warmup and
all others. Bind one or sixteen lowercase b bytes and the key before timing.
Time transaction begin plus preparation of one exact primary UPDATE, then
caller-owned physical commit and optionally an explicit checkpoint. The
`prefix` phase checkpoints after the last commit only. The `checkpoint`
phase checkpoints after every commit. Each phase has the same iteration
count. A skipped checkpoint costs exactly zero in the reported row.
The commit-plus-checkpoint field includes the final prefix settlement only
on its last row. For full prefix cost sum the complete phase. Use adjacent
steady clock readings and keep the first failing outcome.

Require exactly one changed row and the consecutive physical receipt,
including the selected protocol, main and WAL transfer counters and gate
wait. Attribute the bytes and synchronization calls to publication only.
Explicit checkpoint is timed independently. Checkpoint sidecar extent must
be zero. Close and reopen independently. Check total and changed counts and
the exact typed contents of each changed key including warmup. Emit CSV
after verification and successful scratch removal. Reject stream failure.
This diagnostic is outside the protected qualification profile. Elapsed
clock observations and native calls establish neither media amplification
nor crash qualification.

Load requires N input tuples, O(B) caller scratch for B ≤ 1,024 and
O(I) retained samples for I ≤ 63. Durable setup, update, checkpoint and
verification retain their existing engine limits and workload-dependent
costs. The driver submits two aggregate scans and 2I + 1 point checks.
Reject missing and out-of-range controls, check both types and compare
generation order, output cardinality, time partitions and reopened values.
