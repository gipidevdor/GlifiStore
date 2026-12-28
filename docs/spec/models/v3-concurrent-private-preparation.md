# Concurrent preparation of private V3 SQL mutations

- Requirements `GFS-TX-001`, `GFS-SQL-001`, `GFS-FINAL-PAGED-HTAP-001`.
- Composition [private transactions](v3-private-paged-sql.md),
  [reader lanes](v3-concurrent-select.md),
  [durable transport](v3-durable-read-overlap.md) and
  [table dependencies](concurrent-table-writers.md).

A thread-confined transaction retains one immutable file-issued epoch. Its
private SQL preparation reads only the stable published file and its own
private rows. It may read that file while other private transactions and
SELECTs are preparing. Final destination selection, validation against the
latest root and publication remain serialized under the writer authority.

## Guarded transitions and ownership

| State and guard | Action | Outcome |
| --- | --- | --- |
| Active transaction, private mutation requested | Admit one existing cache lane before acquiring shared file access. Check database health under that access. | One bounded participant or ordinary health failure. |
| No private catalog yet | Under shared file access, serialize checkpoint-cache admission with its dedicated mutex. Read or reuse the immutable checkpoint for the exact retained epoch and supplied extent. Release the checkpoint mutex when the owner has been acquired. | Private catalog initialized or the original admission error. |
| Initialized private catalog and shared file access | Register the ordinary table observation, prepare SQL using the admitted lane's binding cache, and install only a complete private transition. Keep private owners confined to the transaction. | Existing affected-row count, checked failure or private rollback semantics. |
| Explicit private consolidation | Use the same lane and read gate for checkpoint acquisition and private layout planning. | Complete private candidate or ordinary failure. |
| Admitted keyless autocommit append, exact extent and cursor already bound under writer and exclusive file ownership | Retain writer ownership and release the exclusive file gate while evaluating input expressions and staging wholly private row bytes. Extend private access through the [checked image plan](v3-durable-read-overlap.md#direct-statement-planning-i). Acquire exclusive file authority before publishing. | Independent shared readers or private transactions can proceed during row staging. The exact published base and accounting proof remain stable. |
| Mutation completion | Release shared file access after all borrowed reads, then return the lane. | No mutable shared row state and no new publication. |
| Commit or active-file mutation | Acquire writer ownership before exclusive file access. A single bounded writer on its exact current owner may [plan privately](v3-durable-read-overlap.md) before acquiring exclusive file access. Validate exact table dependencies, current extent, allocation and redo before publishing. | Existing conflict, rejection, durable acknowledgement or indeterminate outcome. |

Lane admission precedes file access. Reader checkpoint admission, when needed,
follows file access. A [captured writer](v3-bounded-group-commit.md#exact-predecessor-under-writer-ownership)
can try the checkpoint mutex once under sole writer ownership before taking
the file gate. It releases the mutex before proceeding on either outcome.
The checkpoint mutex protects its mutable weak epoch
and immutable checkpoint owner between shared preparations. Exclusive file
access alone excludes all shared preparations and therefore also authorizes
the existing commit-side cache access. No code holding the checkpoint mutex
acquires a lane, writer mutex or file gate. An operation never upgrades its
shared file access. The native file's published root, registry and
accounting witness are stable while shared access is held. During an
admitted transport window the existing nonintersection proof protects them.

The keyless autocommit preparation window begins after parameter admission,
catalog proof and source binding. The prepared input function borrows the
cursor's owning immutable schema, the checked row count and caller-owned
statement and parameters. It has no active-file access or mutable shared
cache authority. The held writer mutex excludes all file/accounting
publication, so those witnesses survive the release. On exceptional unwind
before arm no active-file mutation has occurred and the writer ownership
can be released directly. The ordinary post-evaluation checks and staging
error order remain unchanged. The physical planner additionally borrows
checked positional input only and holds every candidate image privately.
The first shared cache or publication step requires exclusive gate reentry.

Readers and independently prepared transactions check health and exact epoch
ownership before reading. The retained root remains pinned between private
preparation and commit. Multiple prepared writers may hold private changes
simultaneously. Conflict validation and assignment of durable page addresses
still use the current root under the exclusive authority. A failed stage
preserves its preceding owner's ordinary outcome. The existing logical work,
schema, key, capacity and diagnostic ordering is unchanged within a statement.

## Bounds and refinement obligations

The existing participant bound P now includes concurrent private SQL
preparation. At most P invocations use shared lanes. Waiting callers hold
neither shared file access nor the checkpoint mutex. The first checkpoint
acquisition is serialized. Later stages may execute concurrently on their
own owners. The retained immutable checkpoint count and lane cache extent
are unchanged. Private work, memory and staging I/O are the sum of the
admitted invocations' existing per-operation bounds. There is one extra
mutex in a durable database owner. There is no change to physical allocation,
recovery, or the number of WAL synchronization barriers.

Verify distinct transactions beginning on the same epoch with simultaneous
private writes and reads, disjoint commits, conflicting commits, private
errors and rollback, and a reader holding an earlier epoch. Exercise cache
reuse, lane saturation and explicit consolidation under native race checks.
First failure and final state remain separate obligations. Native timing
must distinguish private preparation from serialized durable commit. Bounded
admission does not establish starvation freedom or lock-free progress.
