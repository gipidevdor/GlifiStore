# Parallel work admission in the engine

- Prior contract for GFS-PARALLEL-001 and the SELECT and consolidation pilots.
- Authorities: [engine ownership](engine-concurrency.md),
  [concurrency contract](../concurrency-v1.md), and
  [ADR 0029](../../adr/0029-apple-only-product.md).

`M = (Q, D, Σ, →, Q0, Inv, Out)` has `Q = {Unstarted, Creating, Ready,
Admitting, Running, Joining, Returned}` and `Q0 = {Unstarted}`. Data state
includes the database owner, configured worker limit, joinable executor owner,
batch admission state, borrowed inputs, output destinations and caller.

Modes are serial, per-table parallel consolidation, batched consolidation
across tables, parallel SELECT materialization, parallel SELECT count scans,
consolidation ranges, snapshot page discovery and snapshot CRC32C.
The same `max_workers` value bounds every admitted batch, including its caller.
Options and positive minimum-work thresholds are fixed on a successful open.
SELECT count scans, consolidation ranges and both snapshot modes are
[enabled by default](default-parallel-admission.md). Catalog-wide scheduling
and SELECT materialization require explicit selection. Each threshold is
measured in the documented unit of its operator.
Values above an operator's maximum workload prevent its admission.

| State and guard | Transition and outcome |
| --- | --- |
| Open in any mode | Validate the worker limit using the existing rules and reject zero thresholds. Start with no executor and retain the selected flags and thresholds in the database owner. |
| Serial or below an operator threshold | Run the existing serial operator without creating a pool. |
| Eligible operation, no executor | Under the executor initialization mutex, create at most one pool. Installation succeeds once. On failure there is no newly installed pool and the operation handles the checked resource outcome according to its own model. |
| Eligible operation, executor exists | Borrow the stable pool while retaining the database owner. Release the initialization mutex before attempting a batch. |
| Idle pool admits batch | Provide only live borrowed inputs and disjoint writable outputs. The pool performs bounded indexed work with the caller and joins started work before returning. |
| Busy pool rejects batch | Receive `busy` before any callback begins. The operator may execute its serial path with the original inputs. |
| Joined success or error | Consume completed outputs only on success. Release any private output on failure. No worker accesses these borrows after the call returns. |

The pool is shared by SELECT, consolidation and snapshot preparation. Pool
initialization acquires the executor mutex. Snapshot preparation calls it from
under the commit mutex. Worker callbacks take neither mutex, and ordinary
executor acquisition releases its lock before submission. A transaction retains its
catalog and database owners through a synchronous SQL call. SELECT workers
read immutable or thread-confined snapshot data. Consolidation workers own
disjoint elements of a private candidate. Snapshot workers compare immutable
payloads, store independent marks or calculate CRC32C partials. The caller joins before using
any output, installing a segment, or starting native writes. The original
writer authority determines the outcome of concurrent commits.

The worker limit applies to one admitted batch per database. Other caller
threads can run serial fallbacks at the same time. Multiple databases can each
have a pool. The engine supplies no process-wide CPU budget, FIFO fairness or
scheduler-independent latency guarantee. The initialization mutex can block only
around creation and retrieval. Existing worker-completion guarantees and access
lifetimes remain obligations at each call site.

A fixed partition plan binds an item extent `N` and requested upper bound `P`
at construction. Its private range count is `min(N, P)`. If that count is zero,
the plan contains no ranges. Otherwise it stores the quotient and remainder of
dividing `N` by the count. The first remainder ranges are one item larger than
the others. A caller supplies an index below the plan count, which proves each
half-open interval is nonempty, ordered and within `N`, including at the largest
representable extent. The plan is a constant-size value. Creating a plan and
resolving a range both take constant work and allocate no memory.

Prior review checks the ownership transfer at creation, the lifetime of the
borrowed pool across SQL and consolidation, release of the mutex before batch
execution, and one shared pool without a second persistence or visibility
authority. Witnesses should cover serial and eligible admission, unchanged SQL
results and errors, concurrent callers, and deterministic busy fallback. A
passing witness does not discharge general C++ memory-model or liveness proofs.

`detail::acquire_executor` implements the initialization transition. SELECT,
`Database::consolidate`, and full file commits use the returned pool while
retaining the database. The [earlier native campaign](../../../engineering/evidence/parallel-engine-local-2026-11-29/README.md)
records bounded witnesses and measurements for the original schedules.
