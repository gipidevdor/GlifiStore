# Native concurrent and process-loss comparison

This opt-in native benchmark uses an admitted durable three-column relation:
`sample(id INTEGER PRIMARY KEY, v1 BIGINT, v2 BIGINT)`. Row identities range
from 1 through N. Row 1 begins at `(1,0,0)` and other rows contain the
exact deterministic integers `id % 997 - 498` and `id % 8`. Admission is
64–100,000 rows, 1–10,000 attempts per client, and 1, 2, 4 or 8 clients.
The mixed workload admits only 2, 4 or 8 clients and at most 128 attempts
per client to bound the number of durable generations. The process-loss
workload admits one client, with exactly one attempt. All files are fresh
children of a private fixture directory supplied by the runner. The tool
never removes an input file. Existing main, lock and redo names, including
symlinks, reject fixture creation. The runner owns cleanup and any overall
process deadline.

## Guarded states and observations

| State/event | Guard, transition and observation |
| --- | --- |
| Arguments | Known engine and workload, admitted dimensions and a fresh fixture path; reject before opening an owner. |
| Setup | Create and load the fixture in one explicit transaction, using batches of at most 32 rows; checkpoint the reference fixture. Consolidate only the requested native profile. Establish the initial row count and value. |
| Ready | Keep one stationary native Database alive for all callers, with the normal internal worker policy. The reference profile opens one durable connection per client, serially before launching threads. Each reference connection remains exclusive to its assigned thread. Allocate local result and latency vectors before timing. |
| Start | Launch all workers before releasing the start latch; workers acknowledge readiness before release. If thread creation fails, cancel and release admitted workers, join them and abort. Record wall time after readiness and through joining all workers. |
| Read | Each client issues one primary-key query per attempt with a deterministic mix of row 1 and other identities. Verify exact row shape and values against the independent fixture rule. In the mixed mode, row 1 has a successful writer sequence number `s` and value `-s`; each client verifies monotonic observations and the acknowledged lower bound from before invocation. A checked busy is a rejected attempt with its own latency sample. Unexpected errors abort the observation after joining all workers. |
| Write | In mixed mode client 0 alone owns the writer. Each attempt stages a two-column point UPDATE on row 1 in an explicit transaction, and commits it using the configured durable contract. Record the attempt number before execution and record successful attempt identities and acknowledgment only after commit returns. A checked busy must leave no committed change and be rolled back where necessary. Do not retry. Other failures abort the observation; in particular, an indeterminate outcome cannot contribute to accepted throughput. |
| Joined | Join all workers before inspecting local vectors, check every observed write sequence belongs to the committed sequence set (or is zero). Verify the final row 1 and table count with a separate query. The exact final sequence is the last acknowledged commit or zero. Check the reference checkpoint and measure it separately after quiescence. |
| Record | Output accepted read/write and busy samples and wall duration, counts, file sizes and process metrics. A success-only latency vector never contains a busy attempt; the total attempt count is reconciled. The process-wide physical cache remains uncontrolled. |

The reader-only and mixed workload use the same public operation shapes and
fresh SQL calls for both engines. In the mixed mode the reference connection
commits with WAL and FULL synchronization, then truncates its WAL in a
separate post-join checkpoint interval. The native commit retires its own WAL
within the acknowledged operation. Checkpoint-inclusive wall time is available
separately. Checkpoint execution does not overlap readers. The measure includes
both successful and rejected attempts in wall time and never interprets busy
as success. This is a fixed-count point-access workload with a single writer,
not an open-loop server latency distribution or standardized transaction suite.

## Process-loss control

The parent launches a native child process using the current executable's
explicit absolute path and an argument vector; no shell is used. The child
creates its own fresh durable fixture, rejecting existing input paths even
when the internal child mode is invoked directly. It then durably commits
row 1 as `(1,1,-1)`, then stages `(1,2,-2)` in a second transaction and verifies
its private view. The child stops itself using SIGSTOP only at that checked state. The parent
observes the owned child stopped by this signal, sends SIGKILL to that child
and reaps the matching signal termination before inspecting files. Neither
database nor transaction destructors run in the interrupted child. The parent
then measures the size of the surviving main/redo files, the time
for open, and separate verification of the full ordered relation. The complete
initial values and acknowledged committed tuple must survive, and the staged
uncommitted value must be absent. The initial reference fixture was checkpointed, but the child deliberately
does not checkpoint after the acknowledged update.
Native commit normally retires its WAL. The observation measures process loss
and reopening with these actual persisted states, not hardware power interruption
or forced replay of a log that was already retired. The emitted process metrics
cover the parent's reopen, verification, checkpoint and owner release, not
the separate child process. The setup timer records the full child interval.

## Invariants, cost and bounds

The start latch is released only when all workers acknowledge readiness or
when cancellation is published before its release. Reader sample vectors and
writer outcome vectors have a single producer and are read only after the join;
the stationary native database and reference connections outlive all borrowers.
Each native transaction is thread-confined. A release/acquire atomic sequence
records the last acknowledged commit, and its native `is_lock_free()` result is
reported separately. An observed row cannot precede the
reader's acquired lower bound. Before publication the writer stages its
sequence, and after joining only acknowledged sequences may appear in read
observations. Atomic representation progress does not imply operation progress.
The benchmark relies on the documented [native ownership](engine-concurrency.md)
and [client concurrency](../concurrency-v1.md) contracts, including serialized
file-backed SELECTs and commit under the shared authority. Reference connections
are never used simultaneously by two participants.

For N rows, P clients and A attempts, the fixture issues O(N) row bindings
and bounded 32-row batches, with O(1) temporary batch size. Timed dispatch
issues exactly P×A attempts (the writer occupies one of P), with O(P×A)
owned sample and witness space and O(P×A) validation work. The busy rejection
path has no unbounded retry. Full post-loss verification owns at most N rows
of three cells and traverses them once. Database storage, execution and I/O
costs remain engine-specific and are measured, not inferred from the driver's
bounds. The mixed cap limits writer attempts to 128; scratch capacity, operating
system deadlines and scheduler availability remain the runner's responsibility.
The output represents verified trial outcomes and does not establish fairness,
physical durability equivalence or a universal throughput claim.
